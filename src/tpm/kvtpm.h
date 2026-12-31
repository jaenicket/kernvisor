// Schnittstelle zwischen dem Kernel (tpm.c) und der TPM-Referenz (box.c, plat.c)
#pragma once
#include <stdint.h>
#define KV_NVSIZE 16384u
#define KV_CMDSIZE 3968u                            // Platz für Befehl und Antwort
extern unsigned char kv_nv[KV_NVSIZE]; extern int kv_nv_changed;
int kv_tpm_power(const unsigned char* nv); uint32_t kv_tpm_exec(unsigned char* cmd, uint32_t n, unsigned char* rsp, uint32_t cap);
void kv_tpm_rnd(void* b, uint32_t n); uint64_t kv_tpm_ms(void);
// Briefkasten: Aufträge und Ergebnisse. Alles, was die Referenz hineinschreibt, gilt dem Kernel als ungeprüft.
enum { KV_DONE = 1, KV_RND };
struct kv_box { uint32_t power, nvok, n, res, fail; volatile uint32_t canc; volatile uint64_t ms; unsigned char rnd[64], cmd[4096], rsp[4096], nv[KV_NVSIZE]; } __attribute__((aligned(4096)));
extern struct kv_box kv_box;
void kv_box_main(void);
