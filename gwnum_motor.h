#ifndef M35_GWNUM_MOTOR_H
#define M35_GWNUM_MOTOR_H
/* Adapter for modern gwnum (30.x/31.x). No third-party implementation bundled.
   API: gwnum.h and tutorial.txt, Prime95 source distribution. */
#include "gwnum.h"
typedef struct { gwhandle h; gwnum x; uint32_t *words; uint32_t cap; double maxerr; } GWEngine;
static unsigned gw_larger = 0;
static void gw_check(GWEngine *g) {
    double err = gw_get_maxerr(&g->h);
    if (!isfinite(err) || err >= 0.40 || gw_test_for_error(&g->h)) {
        fprintf(stderr,"gwnum: numerical failure (maxerr=%.6f, flags=%u). This state will not be saved.\n",err,(unsigned)gw_test_for_error(&g->h));
        fail("restart from a trusted earlier checkpoint or use --fresh --gw-larger 1");
    }
    if (err > g->maxerr) g->maxerr = err;
}
static void gw_engine_init(GWEngine *g,unsigned long p,mpz_srcptr x,int threads) {
    gwinit(&g->h);
    gwset_num_threads(&g->h,threads);
    if(gw_larger) gwset_larger_fftlen_count(&g->h,gw_larger);
    int rc = gwsetup(&g->h,1.0,2,p,-1);
    if(rc) { char msg[256]; gwerror_text(&g->h,rc,msg,sizeof msg); fprintf(stderr,"gwsetup: %d: %s\n",rc,msg); gwdone(&g->h); fail("gwnum does not support this configuration"); }
    g->x=gwalloc(&g->h); if(!g->x)fail("gwalloc out of memory");
    g->cap=(uint32_t)((p+31)/32+32); g->words=alloc(g->cap,sizeof(uint32_t));
    size_t n=0; mpz_export(g->words,&n,-1,sizeof(uint32_t),0,0,x);
    if(n) binarytogw(&g->h,g->words,(uint32_t)n,g->x); else u64togw(&g->h,0,g->x);
    gwsetaddin(&g->h,-2); gwerror_checking(&g->h,1); gw_clear_maxerr(&g->h); g->maxerr=0;
    char desc[256]; gwfft_description(&g->h,desc);
    fprintf(stderr,"gwnum %s | %s | threads=%d | approx. base memory %.1f MiB (excluding temporaries)\n",GWNUM_VERSION,desc,threads,((double)gwmemused(&g->h)+gwnum_size(&g->h)+4.0*g->cap)/1048576.0);
}
static void gw_engine_step(GWEngine *g,int pipeline) {
    gwsquare2(&g->h,g->x,g->x,GWMUL_ADDINCONST | (pipeline?GWMUL_STARTNEXTFFT:0));
    gw_check(g);
}
static void gw_engine_get(GWEngine *g,mpz_ptr x,mpz_srcptr N) {
    /* Caller disables pipeline on the last step before ANY export. */
    if(!gwnum_is_not_ffted(&g->h,g->x))fail("partial FFT state before export");
    long n=gwtobinary(&g->h,g->x,g->words,g->cap);
    if(n<0||(unsigned long)n>g->cap)fail("gwtobinary failed");
    gw_check(g);
    mpz_import(x,(size_t)n,-1,sizeof(uint32_t),0,0,g->words);
    if(mpz_cmp(x,N)>=0)fail("noncanonical gwnum residue");
}
static void gw_engine_free(GWEngine *g){gwfree(&g->h,g->x);gwdone(&g->h);free(g->words);}
#endif
