// Hashfunktionen des TPM aus BearSSL
#ifndef HASH_LIB_DEFINED
#define HASH_LIB_DEFINED
#define HASH_LIB_BEAR
#include <bearssl_hash.h>
#define tpmHashStateSHA1_t   br_sha1_context
#define tpmHashStateSHA256_t br_sha256_context
#define tpmHashStateSHA384_t br_sha384_context
#define tpmHashStateSHA512_t br_sha512_context
#ifdef _CRYPT_HASH_C_
typedef BYTE*       PBYTE;
typedef const BYTE* PCBYTE;
#define HASH_START_METHOD_DEF void(HASH_START_METHOD)(PANY_HASH_STATE state)
#define HASH_START(hashState) ((hashState)->def->method.start)(&(hashState)->state);
#define HASH_DATA_METHOD_DEF void(HASH_DATA_METHOD)(PANY_HASH_STATE state, PCBYTE buffer, size_t size)
#define HASH_DATA(hashState, dInSize, dIn) ((hashState)->def->method.data)(&(hashState)->state, dIn, dInSize)
#define HASH_END_METHOD_DEF void(HASH_END_METHOD)(PANY_HASH_STATE state, BYTE * buffer)
#define HASH_END(hashState, buffer) ((hashState)->def->method.end)(&(hashState)->state, buffer)
#define HASH_STATE_COPY_METHOD_DEF void(HASH_STATE_COPY_METHOD)(PANY_HASH_STATE to, PCANY_HASH_STATE from, size_t size)
#define HASH_STATE_COPY(o, i) ((i)->def->method.copy)(&(o)->state, &(i)->state, (i)->def->contextSize)
#define HASH_STATE_EXPORT_METHOD_DEF void(HASH_STATE_EXPORT_METHOD)(BYTE * to, PCANY_HASH_STATE from, size_t size)
#define HASH_STATE_EXPORT(to, f) ((f)->def->method.copyOut)(&(((BYTE*)(to))[offsetof(HASH_STATE, state)]), &(f)->state, (f)->def->contextSize)
#define HASH_STATE_IMPORT_METHOD_DEF void(HASH_STATE_IMPORT_METHOD)(PANY_HASH_STATE to, const BYTE* from, size_t size)
#define HASH_STATE_IMPORT(t, from) ((t)->def->method.copyIn)(&(t)->state, &(((const BYTE*)(from))[offsetof(HASH_STATE, state)]), (t)->def->contextSize)
void kv_sha1_end(br_sha1_context*, BYTE*); void kv_sha256_end(br_sha256_context*, BYTE*); void kv_sha384_end(br_sha384_context*, BYTE*); void kv_sha512_end(br_sha512_context*, BYTE*);
// Ein eingelesener Zustand stammt aus einem mit HMAC geschützten Kontext. Den Zeiger darin setzt der Host trotzdem selbst.
#define KV_IMPORT(n) static void kv_##n##_import(br_##n##_context* t, const BYTE* f, size_t z) { memcpy(t, f, z); t->vtable = &br_##n##_vtable; }
KV_IMPORT(sha1) KV_IMPORT(sha256) KV_IMPORT(sha384) KV_IMPORT(sha512)
#define tpmHashStart_SHA1         br_sha1_init
#define tpmHashData_SHA1          br_sha1_update
#define tpmHashEnd_SHA1           kv_sha1_end
#define tpmHashStateCopy_SHA1     memcpy
#define tpmHashStateExport_SHA1   memcpy
#define tpmHashStateImport_SHA1   kv_sha1_import
#define tpmHashStart_SHA256       br_sha256_init
#define tpmHashData_SHA256        br_sha256_update
#define tpmHashEnd_SHA256         kv_sha256_end
#define tpmHashStateCopy_SHA256   memcpy
#define tpmHashStateExport_SHA256 memcpy
#define tpmHashStateImport_SHA256 kv_sha256_import
#define tpmHashStart_SHA384       br_sha384_init
#define tpmHashData_SHA384        br_sha384_update
#define tpmHashEnd_SHA384         kv_sha384_end
#define tpmHashStateCopy_SHA384   memcpy
#define tpmHashStateExport_SHA384 memcpy
#define tpmHashStateImport_SHA384 kv_sha384_import
#define tpmHashStart_SHA512       br_sha512_init
#define tpmHashData_SHA512        br_sha512_update
#define tpmHashEnd_SHA512         kv_sha512_end
#define tpmHashStateCopy_SHA512   memcpy
#define tpmHashStateExport_SHA512 memcpy
#define tpmHashStateImport_SHA512 kv_sha512_import
#endif
#define LibHashInit()
#define HashLibSimulationEnd()
#endif
