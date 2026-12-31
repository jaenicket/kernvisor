// AES des TPM aus BearSSL: Umsetzung ohne Tabellen, die Laufzeit hängt nicht vom Schlüssel ab
#ifndef SYM_LIB_DEFINED
#define SYM_LIB_DEFINED
#define SYM_LIB_BEAR
#include <bearssl_block.h>
#if ALG_SM4 || ALG_CAMELLIA
#error "Nur AES ist vorhanden"
#endif
typedef void (*TpmCryptSetSymKeyCall_t)(void* keySchedule, BYTE* out, const BYTE* in);
typedef union { br_aes_ct64_cbcenc_keys e; br_aes_ct64_cbcdec_keys d; } tpmKeyScheduleAES;
#define SWIZZLE(keySchedule, in, out) (void*)(keySchedule), (BYTE*)(out), (const BYTE*)(in)
#define TpmCryptSetEncryptKeyAES(key, bits, sched) (br_aes_ct64_cbcenc_init(&(sched)->e, key, (bits) / 8), 0)
#define TpmCryptSetDecryptKeyAES(key, bits, sched) (br_aes_ct64_cbcdec_init(&(sched)->d, key, (bits) / 8), 0)
void TpmCryptEncryptAES(void* keySchedule, BYTE* out, const BYTE* in);
void TpmCryptDecryptAES(void* keySchedule, BYTE* out, const BYTE* in);
typedef union tpmCryptKeySchedule_t tpmCryptKeySchedule_t;
#define SymLibSimulationEnd()
#endif
