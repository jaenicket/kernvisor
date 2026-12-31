// Bindeglied zwischen der TPM-Referenz und BearSSL: große Zahlen, elliptische Kurven, AES und Hashfunktionen.
// Alles mit geheimen Schlüsseln (Potenzieren, Punktmultiplikation, AES) übernimmt BearSSL mit gleichbleibender Laufzeit. Die Division hier dient dem Rest.
#include "inner.h"
#include "Tpm.h"
typedef unsigned __int128 u128;
typedef crypt_uword_t W;
#define MAXW (2 * BITS_TO_CRYPT_WORDS(LARGEST_NUMBER_BITS) + 4)
_Static_assert(sizeof(W) == 8, "nur 64 Bit");

int BnSupportLibInit(void) { return TRUE; }
BOOL BnMathLibraryCompatibilityCheck(void) { return TRUE; }

BOOL BnMult(bigNum r, bigConst a, bigConst b)
{
    W t[MAXW] = {0}; size_t n = a->size + b->size;
    pAssert(n <= MAXW);
    for(size_t i = 0; i < a->size; i++) {
        W c = 0;
        for(size_t j = 0; j < b->size; j++) { u128 x = (u128)a->d[i] * b->d[j] + t[i + j] + c; t[i + j] = (W)x; c = (W)(x >> 64); }
        t[i + b->size] = c;
    }
    while(n && !t[n - 1]) n--;
    pAssert(n <= r->allocated);
    memcpy(r->d, t, n * 8); BnSetTop(r, n);
    return TRUE;
}

static W div128(W hi, W lo, W d, W* rem) { W q; __asm__("divq %4" : "=a"(q), "=d"(*rem) : "a"(lo), "d"(hi), "r"(d) : "cc"); return q; }     // hi < d

// Schulmethode nach Knuth, Algorithmus D
BOOL BnDiv(bigNum quo, bigNum rem, bigConst a, bigConst b)
{
    W u[MAXW + 1], v[MAXW], q[MAXW] = {0}; size_t m = a->size, n = b->size;
    pAssert(n != 0 && b->d[n - 1] != 0);
    if(m < n) { if(rem) BnCopy(rem, a); if(quo) BnSetWord(quo, 0); return TRUE; }
    pAssert(m < MAXW);
    int s = __builtin_clzll(b->d[n - 1]);
    for(size_t i = n; i--;) v[i] = b->d[i] << s | (s && i ? b->d[i - 1] >> (64 - s) : 0);
    u[m] = s ? a->d[m - 1] >> (64 - s) : 0;
    for(size_t i = m; i--;) u[i] = a->d[i] << s | (s && i ? a->d[i - 1] >> (64 - s) : 0);
    for(size_t j = m - n + 1; j--;) {
        W qh, rh; BOOL over = FALSE;
        if(u[j + n] >= v[n - 1]) { qh = ~(W)0; u128 x = (u128)u[j + n - 1] + v[n - 1]; rh = (W)x; over = x >> 64 != 0 || u[j + n] > v[n - 1]; }
        else qh = div128(u[j + n], u[j + n - 1], v[n - 1], &rh);
        while(n > 1 && !over && (u128)qh * v[n - 2] > ((u128)rh << 64 | u[j + n - 2])) { qh--; u128 x = (u128)rh + v[n - 1]; rh = (W)x; over = x >> 64 != 0; }
        W c = 0, w = 0;
        for(size_t i = 0; i < n; i++) { u128 p = (u128)qh * v[i] + c; c = (W)(p >> 64); W l = (W)p, o = u[i + j]; W d = o - l, e = d - w; w = (o < l) | (d < w); u[i + j] = e; }
        W o = u[j + n], d = o - c, e = d - w; w = (o < c) | (d < w); u[j + n] = e;
        while(w) { qh--; W k = 0; for(size_t i = 0; i < n; i++) { u128 x = (u128)u[i + j] + v[i] + k; u[i + j] = (W)x; k = (W)(x >> 64); } u[j + n] += k; if(k) w = 0; }
        q[j] = qh;
    }
    if(quo) { size_t k = m - n + 1; while(k && !q[k - 1]) k--; pAssert(k <= quo->allocated); memcpy(quo->d, q, k * 8); BnSetTop(quo, k); }
    if(rem) { for(size_t i = 0; i < n; i++) v[i] = u[i] >> s | (s ? u[i + 1] << (64 - s) : 0); size_t k = n; while(k && !v[k - 1]) k--; pAssert(k <= rem->allocated); memcpy(rem->d, v, k * 8); BnSetTop(rem, k); }
    return TRUE;
}

BOOL BnModMult(bigNum r, bigConst a, bigConst b, bigConst m) { BN_VAR(t, LARGEST_NUMBER_BITS * 2); return BnMult(t, a, b) && BnDiv(NULL, r, t, m); }

BOOL BnGcd(bigNum g, bigConst a, bigConst b)
{
    BN_VAR(x, LARGEST_NUMBER_BITS); BN_VAR(y, LARGEST_NUMBER_BITS); BN_VAR(t, LARGEST_NUMBER_BITS);
    BnCopy(x, a); BnCopy(y, b);
    while(!BnEqualZero(y)) { BnDiv(NULL, t, x, y); BnCopy(x, y); BnCopy(y, t); }
    return BnCopy(g, x);
}

// Erweiterter Euklid. s und t bleiben kleiner als m, ihr Vorzeichen wechselt in jedem Schritt.
BOOL BnModInverse(bigNum r, bigConst a, bigConst m)
{
    BN_VAR(x, LARGEST_NUMBER_BITS); BN_VAR(y, LARGEST_NUMBER_BITS); BN_VAR(q, LARGEST_NUMBER_BITS); BN_VAR(z, LARGEST_NUMBER_BITS);
    BN_VAR(s, LARGEST_NUMBER_BITS + 64); BN_VAR(t, LARGEST_NUMBER_BITS + 64); BN_VAR(p, LARGEST_NUMBER_BITS * 2);
    BOOL neg = FALSE;
    BnCopy(x, m); BnDiv(NULL, y, a, m); BnSetWord(s, 0); BnSetWord(t, 1);
    while(!BnEqualZero(y)) {
        BnDiv(q, z, x, y); BnCopy(x, y); BnCopy(y, z);
        BnMult(p, q, t); BnAdd(p, p, s); BnCopy(s, t);
        if(BnEqualZero(y)) break;                   // s gehört jetzt zum größten gemeinsamen Teiler
        BnCopy(t, p); neg = !neg;
    }
    if(!BnEqualWord(x, 1)) return FALSE;
    BnDiv(NULL, s, s, m);
    if(neg && !BnEqualZero(s)) BnSub(s, m, s);
    return BnCopy(r, s);
}

static void bytes(BYTE* o, size_t n, bigConst a) { for(size_t i = 0; i < n; i++) { size_t k = n - 1 - i; o[i] = k / 8 < a->size ? (BYTE)(a->d[k / 8] >> (k % 8 * 8)) : 0; } }
static void number(bigNum r, const BYTE* b, size_t n)
{
    size_t w = (n + 7) / 8; pAssert(w <= r->allocated); memset(r->d, 0, w * 8);
    for(size_t i = 0; i < n; i++) { size_t k = n - 1 - i; r->d[k / 8] |= (W)b[i] << (k % 8 * 8); }
    while(w && !r->d[w - 1]) w--;
    BnSetTop(r, w);
}

#define NB (LARGEST_NUMBER_BITS / 8)
BOOL BnModExp(bigNum r, bigConst a, bigConst e, bigConst m)
{
    BYTE b[NB], x[NB]; uint32_t mi[NB / 4 + NB / 124 + 4], ai[NB / 4 + NB / 124 + 4]; uint64_t tmp[37 * (NB * 8 / 62 + 2)];
    size_t n = (BnSizeInBits(m) + 7) / 8, k = (BnSizeInBits(e) + 7) / 8; BN_VAR(t, LARGEST_NUMBER_BITS);
    if(BnIsEven(m) || n > NB || k > NB || BnEqualWord(m, 1)) return FALSE;
    if(k == 0) { BnSetWord(r, 1); return TRUE; }
    BnDiv(NULL, t, a, m); bytes(b, n, m); br_i31_decode(mi, b, n);
    bytes(b, n, t); if(!br_i31_decode_mod(ai, b, n, mi)) return FALSE;
    bytes(x, k, e);
    if(!br_i62_modpow_opt(ai, x, k, mi, br_i31_ninv31(mi[1]), tmp, sizeof tmp / 8)) return FALSE;
    br_i31_encode(b, n, ai); number(r, b, n);
    MemorySet(b, 0, sizeof b); MemorySet(x, 0, sizeof x); MemorySet(ai, 0, sizeof ai); MemorySet(tmp, 0, sizeof tmp);
    return TRUE;
}

// ---- Elliptische Kurven. Punkte stehen immer in affiner Form (z = 1), z = 0 ist der Punkt im Unendlichen.
#define PB (MAX_ECC_KEY_BITS / 8)
static int curve(const bigCurveData* E, size_t* n) { switch(AccessCurveConstants(E)->curveId) { case TPM_ECC_NIST_P256: *n = 32; return BR_EC_secp256r1; case TPM_ECC_NIST_P384: *n = 48; return BR_EC_secp384r1; default: *n = 0; return 0; } }
static void pt(BYTE* o, pointConst p, size_t n) { o[0] = 4; bytes(o + 1, n, p->x); bytes(o + 1 + n, n, p->y); }
static BOOL out(bigPoint r, const BYTE* b, size_t n, BOOL ok) { if(!ok) { BnSetWord(r->x, 0); BnSetWord(r->y, 0); BnSetWord(r->z, 0); return FALSE; } number(r->x, b + 1, n); number(r->y, b + 1 + n, n); BnSetWord(r->z, 1); return TRUE; }
static BOOL small(BYTE* o, size_t n, bigConst d, const bigCurveData* E) { BN_VAR(t, MAX_ECC_KEY_BITS); BnDiv(NULL, t, d, BnCurveGetOrder(AccessCurveConstants(E))); bytes(o, n, t); return !BnEqualZero(t); }

BOOL BnEccModMult(bigPoint r, pointConst s, bigConst d, const bigCurveData* E)
{
    size_t n; int c = curve(E, &n); BYTE p[1 + 2 * PB], k[PB]; BOOL ok = FALSE;
    if(!s) s = BnCurveGetG(AccessCurveConstants(E));
    if(c && !BnEqualZero(s->z) && BnSizeInBits(s->x) <= n * 8 && BnSizeInBits(s->y) <= n * 8 && small(k, n, d, E)) { pt(p, s, n); ok = br_ec_prime_i31.mul(p, 1 + 2 * n, k, n, c) == 1; }
    ok = out(r, p, n, ok); MemorySet(k, 0, sizeof k);
    return ok;
}
BOOL BnEccModMult2(bigPoint r, pointConst s, bigConst d, pointConst q, bigConst u, const bigCurveData* E)
{
    size_t n; int c = curve(E, &n); BYTE a[1 + 2 * PB], b[1 + 2 * PB], x[PB], y[PB]; BOOL ok = FALSE;
    if(!s) s = BnCurveGetG(AccessCurveConstants(E));
    if(!c) return out(r, a, n, FALSE);
    BOOL p = small(x, n, d, E) && !BnEqualZero(s->z), w = small(y, n, u, E) && !BnEqualZero(q->z);       // Summanden, die nicht null sind
    if(BnSizeInBits(s->x) > n * 8 || BnSizeInBits(s->y) > n * 8 || BnSizeInBits(q->x) > n * 8 || BnSizeInBits(q->y) > n * 8) return out(r, a, n, FALSE);
    pt(a, s, n); pt(b, q, n);
    if(p && w) ok = br_ec_prime_i31.muladd(a, b, 1 + 2 * n, x, n, y, n, c) == 1;
    else if(p) ok = br_ec_prime_i31.mul(a, 1 + 2 * n, x, n, c) == 1;
    else if(w) { memcpy(a, b, sizeof a); ok = br_ec_prime_i31.mul(a, 1 + 2 * n, y, n, c) == 1; }
    ok = out(r, a, n, ok); MemorySet(x, 0, sizeof x); MemorySet(y, 0, sizeof y);
    return ok;
}
BOOL BnEccAdd(bigPoint r, pointConst s, pointConst q, const bigCurveData* E) { BN_VAR(one, 64); BnSetWord(one, 1); return BnEccModMult2(r, s, one, q, one, E); }
bigCurveData* BnCurveInitialize(bigCurveData* d, TPM_ECC_CURVE id) { *d = BnGetCurveData(id); return *d ? d : NULL; }
void BnCurveFree(bigCurveData* E) { (void)E; }

// ---- AES: ein Block im Modus CBC mit leerem Startwert ist genau eine Verschlüsselung
void TpmCryptEncryptAES(void* k, BYTE* o, const BYTE* i) { BYTE iv[16] = {0}, b[16]; memcpy(b, i, 16); br_aes_ct64_cbcenc_run(k, iv, b, 16); memcpy(o, b, 16); }
void TpmCryptDecryptAES(void* k, BYTE* o, const BYTE* i) { BYTE iv[16] = {0}, b[16]; memcpy(b, i, 16); br_aes_ct64_cbcdec_run(k, iv, b, 16); memcpy(o, b, 16); }
void kv_sha1_end(br_sha1_context* c, BYTE* o) { br_sha1_out(c, o); }
void kv_sha256_end(br_sha256_context* c, BYTE* o) { br_sha256_out(c, o); }
void kv_sha384_end(br_sha384_context* c, BYTE* o) { br_sha384_out(c, o); }
void kv_sha512_end(br_sha512_context* c, BYTE* o) { br_sha512_out(c, o); }
