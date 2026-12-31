// Umgebung der TPM-Referenz: Speicher, Uhr, Zufall und Angaben zum Hersteller. Alle Variablen liegen im Abschnitt, den tpm.c je VM austauscht.
#include "Platform.h"
#include "kvtpm.h"
unsigned char kv_nv[NV_MEMORY_SIZE];
int kv_nv_changed;
static uint8_t reset, stopped, lost, locality;
static uint32_t rate;
static uint64_t last, frac, now;                  // Uhr des TPM in Millisekunden
_Static_assert(NV_MEMORY_SIZE == KV_NVSIZE, "kvtpm.h");

unsigned char _plat__LocalityGet(void) { return locality; }
int _plat__PhysicalPresenceAsserted(void) { return FALSE; }
int _plat__WasPowerLost(void) { int r = lost; lost = 0; return r; }
int32_t _plat__GetEntropy(unsigned char* b, uint32_t n) { if(n) kv_tpm_rnd(b, n); return n; }

// Der Gast darf die Uhr nur leicht verstellen. Die Bruchteile gehen nicht verloren.
#define NOMINAL 30000u
#define LIMIT 5000u
uint64_t _plat__TimerRead(void)
{
    uint64_t t = kv_tpm_ms();
    if(!last || t < last) last = t;
    frac += (t - last) * NOMINAL; last = t; now += frac / rate; frac %= rate;
    return now;
}
int  _plat__TimerWasReset(void) { int r = reset; reset = 0; return r; }
int  _plat__TimerWasStopped(void) { int r = stopped; stopped = 0; return r; }
void _plat__ClockRateAdjust(_plat__ClockAdjustStep a)
{
    static const int16_t by[7] = {300, 30, 1, 0, -1, -30, -300};
    if(a < -3 || a > 3) return;
    _plat__TimerRead(); rate += by[a + 3];
    if(rate > NOMINAL + LIMIT) rate = NOMINAL + LIMIT;
    if(rate < NOMINAL - LIMIT) rate = NOMINAL - LIMIT;
}

// ---- Dauerhafter Speicher. Auf die Platte schreibt ihn der Host nach jedem Befehl, der ihn verändert hat, noch vor der Antwort an den Gast.
static int in(unsigned o, unsigned n) { return o <= NV_MEMORY_SIZE && n <= NV_MEMORY_SIZE - o; }
int _plat__NVEnable(void* p, size_t n) { (void)p; (void)n; return 0; }
int _plat__GetNvReadyState(void) { return NV_READY; }
int _plat__NvMemoryRead(unsigned o, unsigned n, void* d) { if(!in(o, n)) return FALSE; memcpy(d, kv_nv + o, n); return TRUE; }
int _plat__NvGetChangedStatus(unsigned o, unsigned n, void* d) { return in(o, n) ? memcmp(kv_nv + o, d, n) != 0 : NV_INVALID_LOCATION; }
int _plat__NvMemoryWrite(unsigned o, unsigned n, void* d) { if(!in(o, n)) return FALSE; if(memcmp(kv_nv + o, d, n)) { memcpy(kv_nv + o, d, n); kv_nv_changed = 1; } return TRUE; }
int _plat__NvMemoryClear(unsigned o, unsigned n) { if(!in(o, n)) return FALSE; memset(kv_nv + o, 0xFF, n); kv_nv_changed = 1; return TRUE; }
int _plat__NvMemoryMove(unsigned s, unsigned d, unsigned n) { if(!in(s, n) || !in(d, n)) return FALSE; memmove(kv_nv + d, kv_nv + s, n); kv_nv_changed = 1; return TRUE; }
int _plat__NvCommit(void) { return 0; }
void _plat__TearDown(void) {}
void _plat__GetPlatformManufactureData(uint8_t* d, uint32_t n) { memset(d, 0xFF, n); }

// ---- Angaben zum Gerät
static uint32_t four(const char* s) { return (uint32_t)(uint8_t)s[0] << 24 | (uint8_t)s[1] << 16 | (uint8_t)s[2] << 8 | (uint8_t)s[3]; }
uint32_t _plat__GetManufacturerCapabilityCode() { return four("KVIS"); }
uint32_t _plat__GetVendorCapabilityCode(int i) { return i >= 1 && i <= 4 ? four(&"Kern" "Viso" "r vT" "PM\0\0"[(i - 1) * 4]) : 0; }
uint32_t _plat__GetTpmFirmwareVersionHigh() { return 0x00010000; }
uint32_t _plat__GetTpmFirmwareVersionLow() { return 0; }
uint16_t _plat__GetTpmFirmwareSvn(void) { return 0; }
uint16_t _plat__GetTpmFirmwareMaxSvn(void) { return 0; }
uint32_t _plat__GetTpmType() { return 1; }

// ---- PCR nach dem PC-Client-Profil. Ab Werk ist die Bank mit SHA-256 eingeschaltet.
UINT16 CryptHashGetDigestSize(TPM_ALG_ID); void MemorySet(void*, int, size_t);
static const PCR_Attributes attr[IMPLEMENTATION_PCR] = {
    [0 ... 15] = {1, 0, 0, 0, 0, 0x1F}, [16] = {0, 0, 0, 0, 0x0F, 0x1F}, [17] = {0, 0, 0, 0, 0x10, 0x1C}, [18] = {0, 0, 0, 0, 0x10, 0x1C}, [19] = {0, 0, 0, 0, 0x10, 0x0C},
    [20] = {0, 1, 1, 1, 0x14, 0x0E}, [21] = {0, 1, 1, 1, 0x14, 0x04}, [22] = {0, 1, 1, 1, 0x14, 0x04}, [23] = {0, 0, 0, 0, 0x0F, 0x1F}};
UINT32 _platPcr__NumberOfPcrs() { return IMPLEMENTATION_PCR; }
PCR_Attributes _platPcr__GetPcrInitializationAttributes(UINT32 n) { return attr[n < IMPLEMENTATION_PCR ? n : 0]; }
BOOL _platPcr_IsPcrBankDefaultActive(TPM_ALG_ID a) { return a == TPM_ALG_SHA256; }
TPM_RC _platPcr__GetInitialValueForPcr(UINT32 n, TPM_ALG_ID a, BYTE loc, BYTE* d, uint16_t cap, uint16_t* len)
{
    uint16_t z = CryptHashGetDigestSize(a);
    if(n >= IMPLEMENTATION_PCR || cap < z || !len) return TPM_RC_FAILURE;
    MemorySet(d, attr[n].resetLocality & 0x10 ? 0xFF : 0, z);
    if(n == HCRTM_PCR && z) d[z - 1] = loc;
    *len = z;
    return TPM_RC_SUCCESS;
}

// ---- Einstieg aus tpm.c. Der Abschnitt mit den Variablen ist dabei frisch, nv ist der gespeicherte Inhalt oder 0 für ein fabrikneues TPM.
int kv_tpm_power(const unsigned char* nv)
{
    rate = NOMINAL; reset = stopped = lost = 1;
    if(nv) memcpy(kv_nv, nv, NV_MEMORY_SIZE);
    else { memset(kv_nv, 0xFF, NV_MEMORY_SIZE); if(TPM_Manufacture(1) != 0) return 0; lost = 1; }
    _TPM_Init();
    return 1;
}
uint32_t kv_tpm_exec(unsigned char* cmd, uint32_t n, unsigned char* rsp, uint32_t cap)
{
    unsigned char* p = rsp; uint32_t r = cap;
    ExecuteCommand(n, cmd, &r, &p);
    if(p != rsp && r <= cap) memcpy(rsp, p, r);
    return r;
}
