// Einstieg der TPM-Referenz in ihrem abgeschotteten Bereich (Ring 3). Vom Kernel sieht sie nur den Programmtext und den Briefkasten kv_box.
#include <stdint.h>
#include <string.h>
#include "kvtpm.h"
static void*jb[5];
static void call(long what) { asm volatile("int $0x80" :: "D"(what) : "memory"); }

void kv_tpm_rnd(void* b, uint32_t n)
{
    for(uint8_t* p = b; n;) { uint32_t k = n < sizeof kv_box.rnd ? n : sizeof kv_box.rnd; call(KV_RND); memcpy(p, kv_box.rnd, k); memset(kv_box.rnd, 0, k); p += k; n -= k; }
}
uint64_t kv_tpm_ms(void) { return kv_box.ms; }
int _plat__IsCanceled(void) { return kv_box.canc; }
void _plat__Fail(void) { kv_box.fail = 1; __builtin_longjmp(jb, 1); }

void kv_box_main(void)
{
    volatile int again = 0;
    if(kv_box.power) kv_box.res = !__builtin_setjmp(jb) && kv_tpm_power(kv_box.nvok ? kv_box.nv : 0);
    else
    {
        if(__builtin_setjmp(jb)) again++;          // nach einem inneren Fehler noch einmal: Dann meldet die Referenz ihn dem Gast
        kv_box.res = again > 1 ? 0 : kv_tpm_exec(kv_box.cmd, kv_box.n, kv_box.rsp, KV_CMDSIZE);
    }
    for(;;) call(KV_DONE);
}
