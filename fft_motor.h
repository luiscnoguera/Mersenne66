/* Weighted FFTW prototype; numerical results, not an exact proof. */
#if __has_include(<fftw3.h>)
#include <fftw3.h>
#else
/* Public FFTW 3 ABI declarations for systems with runtime libraries only. */
typedef double fftw_complex[2];
typedef struct fftw_plan_s *fftw_plan;
extern void *fftw_malloc(size_t); extern void fftw_free(void *);
extern fftw_plan fftw_plan_dft_r2c_1d(int,double*,fftw_complex*,unsigned);
extern fftw_plan fftw_plan_dft_c2r_1d(int,fftw_complex*,double*,unsigned);
extern void fftw_execute(const fftw_plan); extern void fftw_destroy_plan(fftw_plan);
extern int fftw_init_threads(void); extern void fftw_plan_with_nthreads(int);
extern void fftw_cleanup_threads(void);
#define FFTW_ESTIMATE (1U<<6)
#endif
static int smooth(int n){for(int q=2;q<=5;q+=(q==2?1:2))while(n%q==0)n/=q;return n==1;}
static int64_t floor2(int64_t x,int b){ /* GCC/Clang on supported x86-64 use arithmetic signed shift. */
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__aarch64__))
 return x>>b;
#else
 return x>=0 ? (x>>b) : -1-((-1-x)>>b);
#endif
}
typedef struct {int p,n,threads; int *offset,*width; double *w,*iw,*a; int64_t *d; fftw_complex *f; fftw_plan forward,back; double maxerr;} FFT;
static void normalize(FFT *s,int balanced){
    int64_t carry=0;
    for(int pass=0;pass<5;pass++){
        for(int i=0;i<s->n;i++){
            if(pass && !carry) return;
            int b=s->width[i];int64_t B=INT64_C(1)<<b;
            int64_t v=s->d[i]+carry;
            carry=floor2(v+(balanced?B/2:0),b);
            s->d[i]=v-carry*B;
        }
        if(!carry)return;
    }
    fail("cyclic carry failed");
}
static void init(FFT *s,int p,int bits,int threads){
    memset(s,0,sizeof(*s));s->p=p;s->threads=threads;s->n=(p+bits-1)/bits;
    while(!smooth(s->n))s->n++;
    if(s->n>p)fail("FFT size exceeds p");
    int n=s->n;
    s->offset=alloc(n+1,sizeof(int));s->width=alloc(n,sizeof(int));s->d=alloc(n,sizeof(int64_t));s->w=alloc(n,sizeof(double));s->iw=alloc(n,sizeof(double));
    s->a=fftw_malloc((size_t)n*sizeof(double));s->f=fftw_malloc((size_t)(n/2+1)*sizeof(fftw_complex));if(!s->a||!s->f)fail("FFT memory");
    for(int i=0;i<=n;i++)s->offset[i]=(int)(((int64_t)i*p+n-1)/n);
    for(int i=0;i<n;i++){
        s->width[i]=s->offset[i+1]-s->offset[i];
        /* Difference computed with integers to avoid cancellation at large p. */
        s->w[i]=exp2((double)((int64_t)s->offset[i]*n-(int64_t)i*p)/n);
        s->iw[i]=1.0/(n*s->w[i]);
    }
    if(!fftw_init_threads())fail("FFTW threads init");
    fftw_plan_with_nthreads(threads);
    s->forward=fftw_plan_dft_r2c_1d(n,s->a,s->f,FFTW_ESTIMATE);
    s->back=fftw_plan_dft_c2r_1d(n,s->f,s->a,FFTW_ESTIMATE);
    if(!s->forward||!s->back)fail("FFT plan");
}
static void from_mpz(FFT *s,const mpz_t x){
    size_t bytes=(s->p+7)/8; unsigned char *a=alloc(bytes+3,1);mpz_export(a,NULL,-1,1,0,0,x);
    for(int i=0;i<s->n;i++){
        int k=s->offset[i]/8,b=s->offset[i]%8;
        uint32_t v=(uint32_t)a[k]|((uint32_t)a[k+1]<<8)|((uint32_t)a[k+2]<<16);
        s->d[i]=(v>>b)&((1U<<s->width[i])-1);
    }
    free(a);normalize(s,1);
}
static void to_mpz(FFT *s,mpz_t x,const mpz_t N){
    size_t bytes=(s->p+7)/8; unsigned char *a=alloc(bytes+3,1);
    normalize(s,0);
    for(int i=0;i<s->n;i++){
        int k=s->offset[i]/8,b=s->offset[i]%8;uint32_t v=(uint32_t)s->d[i]<<b;
        a[k]|=v&255;a[k+1]|=(v>>8)&255;a[k+2]|=(v>>16)&255;
    }
    mpz_import(x,bytes,-1,1,0,0,a);if(mpz_cmp(x,N)==0)mpz_set_ui(x,0);free(a);normalize(s,1);
}
static void fft_step(FFT *s){
    int n=s->n;
#ifdef _OPENMP
#pragma omp parallel for num_threads(s->threads) if(n>=32768 && s->threads>1)
#endif
    for(int i=0;i<n;i++)s->a[i]=(double)s->d[i]*s->w[i];
    fftw_execute(s->forward);
    #ifdef _OPENMP
#pragma omp parallel for num_threads(s->threads) if(n>=32768 && s->threads>1)
#endif
    for(int i=0;i<=n/2;i++){double a=s->f[i][0],b=s->f[i][1];s->f[i][0]=(a-b)*(a+b);s->f[i][1]=2*a*b;}
    fftw_execute(s->back);
    double maxerr=s->maxerr;int bad=0;
#ifdef _OPENMP
#pragma omp parallel for num_threads(s->threads) if(n>=32768 && s->threads>1) reduction(max:maxerr) reduction(|:bad)
#endif
    for(int i=0;i<n;i++){
        double y=s->a[i]*s->iw[i],r=nearbyint(y),err=fabs(y-r);
        if(!isfinite(y)||fabs(y)>0x1p52||err>0.20){bad=1;continue;}
        if(err>maxerr)maxerr=err;
        s->d[i]=(int64_t)r;
    }
    if(bad)fail("FFT rounding guard: reduce bits per digit; previous checkpoint intact");
    s->maxerr=maxerr;s->d[0]-=2;normalize(s,1);
}
static void cleanup(FFT *s){fftw_destroy_plan(s->forward);fftw_destroy_plan(s->back);fftw_free(s->a);fftw_free(s->f);free(s->d);free(s->offset);free(s->width);free(s->w);free(s->iw);fftw_cleanup_threads();}
