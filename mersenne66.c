/* Mersenne66 - exact GMP/mpn and optional weighted FFTW. C11, POSIX. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <limits.h>
#include <signal.h>
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <direct.h>
#define fsync _commit
#define fileno _fileno
#define isatty _isatty
#define access _access
#define unlink _unlink
#define getcwd _getcwd
#ifndef F_OK
#define F_OK 0
#endif
#else
#include <unistd.h>
#include <sys/ioctl.h>
#endif
#include <gmp.h>
#include <zlib.h>
#define MAXP 300000000UL
#define VERSION "1.4.1"
static volatile sig_atomic_t interrupted;
static void stop_signal(int sig){(void)sig;interrupted=1;}
static void progress_clear(void);
static void fail(const char *s){progress_clear();fprintf(stderr,"ERROR: %s\n",s);exit(2);}
static void *alloc(size_t n,size_t s){if(s && n>SIZE_MAX/s)fail("memory size overflow");void *v=calloc(n,s);if(!v)fail("insufficient memory");return v;}
static double now(void){
#ifdef _WIN32
 LARGE_INTEGER t,f; QueryPerformanceCounter(&t); QueryPerformanceFrequency(&f); return (double)t.QuadPart/f.QuadPart;
#else
 struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;
#endif
}
/* Interactive terminals overwrite one line. GUI requests line events explicitly. */
static int progress_events, progress_active;
static const char *stop_file;
static void check_stop(void){if(stop_file&&access(stop_file,F_OK)==0)interrupted=1;}
static void progress_clear(void){if(progress_active){printf("\r%*s\r",progress_active,"");fflush(stdout);progress_active=0;}}
static void emit_progress(const char *line){
 if(progress_events){printf("PROGRESS: %s\n",line);fflush(stdout);}
 else if(isatty(fileno(stdout))){
  int width=120;
#ifdef _WIN32
  CONSOLE_SCREEN_BUFFER_INFO info;if(GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE),&info))width=info.srWindow.Right-info.srWindow.Left+1;
#else
  struct winsize ws;if(ioctl(fileno(stdout),TIOCGWINSZ,&ws)==0&&ws.ws_col)width=ws.ws_col;
#endif
  int len=(int)strlen(line);if(width>1&&len>=width)len=width-1;
  progress_clear();printf("%.*s",len,line);fflush(stdout);progress_active=len;
 }
}
static void duration(double sec,char *buf,size_t n){
 if(!isfinite(sec)||sec<0||sec>1e13){snprintf(buf,n,"--");return;}
 uint64_t t=(uint64_t)ceil(sec);snprintf(buf,n,"%"PRIu64"d %02"PRIu64"h %02"PRIu64"m %02"PRIu64"s",t/86400,t/3600%24,t/60%60,t%60);
}
static void report_progress(const char *phase,uint64_t done,uint64_t start,uint64_t end,double elapsed,const char *unit){
 if(done<=start)return;
 double speed=(done-start)/fmax(elapsed,1e-9);char eta[64],line[240],short_line[160];duration((end-done)/speed,eta,sizeof eta);
 snprintf(line,sizeof line,"%s | %"PRIu64"/%"PRIu64" (%.2f%%) | %.2f %s/s | remaining %"PRIu64" | ETA %s",phase,done,end,100.0*done/(end?end:1),speed,unit,end-done,eta);
 if(!progress_events){snprintf(short_line,sizeof short_line,"%.2f%% | %.2f %s/s | remaining %"PRIu64" | ETA %s",100.0*done/(end?end:1),speed,unit,end-done,eta);emit_progress(short_line);}else emit_progress(line);
}
static void print_path(const char *label,const char *path){
 char cwd[4096];int absolute=path[0]=='/'||path[0]=='\\'||(path[0]&&path[1]==':');
 if(absolute)printf("%s%s\n",label,path);else if(getcwd(cwd,sizeof cwd))printf("%s%s/%s\n",label,cwd,path);else printf("%s%s\n",label,path);fflush(stdout);
}
static int replace_file(const char *tmp,const char *path){
#ifdef _WIN32
 return MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
 return rename(tmp,path)==0;
#endif
}
#ifdef WITH_FFT
#include "fft_motor.h"
#endif
#ifdef WITH_GWNUM
#include "gwnum_motor.h"
#endif
/* Exact limb engine: square, split at bit p, end-around carry. */
#if GMP_NAIL_BITS != 0
#error GMP nails are not supported
#endif
typedef struct {mp_size_t n; unsigned r; mp_limb_t mask; mp_limb_t *x,*sq,*hi,*mod;} Limb;
static void limb_init(Limb *s,unsigned long p){s->n=(p+GMP_NUMB_BITS-1)/GMP_NUMB_BITS;s->r=p%GMP_NUMB_BITS;s->mask=s->r?(((mp_limb_t)1<<s->r)-1):GMP_NUMB_MASK;s->x=alloc(s->n,sizeof(mp_limb_t));s->sq=alloc(2*s->n,sizeof(mp_limb_t));s->hi=alloc(s->n+1,sizeof(mp_limb_t));s->mod=alloc(s->n,sizeof(mp_limb_t));for(mp_size_t i=0;i<s->n;i++)s->mod[i]=GMP_NUMB_MASK;s->mod[s->n-1]=s->mask;}
static void limb_set(Limb *s,const mpz_t x){memset(s->x,0,s->n*sizeof(mp_limb_t));size_t count;mpz_export(s->x,&count,-1,sizeof(mp_limb_t),0,0,x);if(count>(size_t)s->n)fail("limb overflow");}
static void limb_get(Limb *s,mpz_t x){mpz_import(x,s->n,-1,sizeof(mp_limb_t),0,0,s->x);}
static void limb_step(Limb *s){
 mp_size_t n=s->n,used=n;while(used&&s->x[used-1]==0)used--;
 if(used)mpn_sqr(s->sq,s->x,used);
 if(used<n)memset(s->sq+2*used,0,(2*n-2*used)*sizeof(mp_limb_t));
 if(s->r){mpn_rshift(s->hi,s->sq+n-1,n+1,s->r);}else memcpy(s->hi,s->sq+n,n*sizeof(mp_limb_t));
 s->sq[n-1]&=s->mask;
 mp_limb_t carry=mpn_add_n(s->x,s->sq,s->hi,n);
 if(s->r){carry=s->x[n-1]>>s->r;s->x[n-1]&=s->mask;}
 if(carry)mpn_add_1(s->x,s->x,n,carry);
 /* Sum is <= 2N. Canonicalize N and the wrap-around cases 0,1. */
 if(s->x[n-1]==s->mask && mpn_cmp(s->x,s->mod,n)==0)memset(s->x,0,n*sizeof(mp_limb_t));
 if(s->x[0]<2){mp_size_t i=1;while(i<n && !s->x[i])i++;if(i==n){mp_limb_t v=s->x[0];memcpy(s->x,s->mod,n*sizeof(mp_limb_t));mpn_sub_1(s->x,s->x,n,2-v);return;}}
 mpn_sub_1(s->x,s->x,n,2);
}
static void limb_free(Limb *s){free(s->x);free(s->sq);free(s->hi);free(s->mod);}
static void exact_step(mpz_t x,mpz_t t,mpz_t h,const mpz_t N,unsigned long p){mpz_mul(t,x,x);mpz_fdiv_q_2exp(h,t,p);mpz_fdiv_r_2exp(t,t,p);mpz_add(x,t,h);if(mpz_cmp(x,N)>=0)mpz_sub(x,x,N);mpz_sub_ui(x,x,2);if(mpz_sgn(x)<0)mpz_add(x,x,N);}
enum {MPN,GMP,FFT_ENGINE,GW_ENGINE};
static int approximate(int t){return t==FFT_ENGINE||t==GW_ENGINE;}
static const char *names[]={"mpn","gmp","fft","gwnum"};
typedef struct {int type;unsigned long p;mpz_t x,t,h,N;Limb l;
#ifdef WITH_FFT
 FFT f;
#endif
#ifdef WITH_GWNUM
 GWEngine gw;
#endif
} Engine;
static void e_init(Engine *e,int type,unsigned long p,const mpz_t x,int threads,int bits){memset(e,0,sizeof(*e));e->type=type;e->p=p;mpz_inits(e->x,e->t,e->h,e->N,NULL);mpz_setbit(e->N,p);mpz_sub_ui(e->N,e->N,1);mpz_set(e->x,x);if(type==MPN){limb_init(&e->l,p);limb_set(&e->l,x);}else if(type==FFT_ENGINE){
#ifdef WITH_FFT
 init(&e->f,(int)p,bits,threads);from_mpz(&e->f,x);
#else
 (void)threads;(void)bits;fail("FFT not compiled; run make fft");
#endif
}else if(type==GW_ENGINE){
#ifdef WITH_GWNUM
 gw_engine_init(&e->gw,p,x,threads);
#else
 fail("gwnum not compiled; run make gwnum");
#endif
}}
static void e_step(Engine *e,int pipeline){(void)pipeline;if(e->type==MPN)limb_step(&e->l);else if(e->type==GMP)exact_step(e->x,e->t,e->h,e->N,e->p);else if(e->type==GW_ENGINE){
#ifdef WITH_GWNUM
 gw_engine_step(&e->gw,pipeline);
#endif
 }else {
#ifdef WITH_FFT
 fft_step(&e->f);
#endif
}}
static void e_get(Engine *e,mpz_t x){if(e->type==MPN)limb_get(&e->l,x);else if(e->type==GMP)mpz_set(x,e->x);else if(e->type==GW_ENGINE){
#ifdef WITH_GWNUM
 gw_engine_get(&e->gw,x,e->N);
#endif
}else{
#ifdef WITH_FFT
 to_mpz(&e->f,x,e->N);
#endif
}}
static double e_error(Engine *e){
#ifdef WITH_GWNUM
 if(e->type==GW_ENGINE)return e->gw.maxerr;
#endif
#ifdef WITH_FFT
 if(e->type==FFT_ENGINE)return e->f.maxerr;
#endif
 (void)e;return 0;
}
static void e_free(Engine *e){if(e->type==MPN)limb_free(&e->l);else if(e->type==FFT_ENGINE){
#ifdef WITH_FFT
 cleanup(&e->f);
#endif
}else if(e->type==GW_ENGINE){
#ifdef WITH_GWNUM
 gw_engine_free(&e->gw);
#endif
}mpz_clears(e->x,e->t,e->h,e->N,NULL);}
static int prime_p(unsigned long p){if(p<2)return 0;if(p%2==0)return p==2;for(unsigned long d=3;d<=p/d;d+=2)if(p%d==0)return 0;return 1;}
static uint64_t mulmod(uint64_t a,uint64_t b,uint64_t q){return (__uint128_t)a*b%q;}
static uint64_t pow2mod(unsigned long p,uint64_t q){uint64_t r=1,a=2;while(p){if(p&1)r=mulmod(r,a,q);p>>=1;if(p)a=mulmod(a,a,q);}return r;}
/* Every prime divisor of M_p (odd prime p) is 1 mod 2p and +/-1 mod 8.
   Test via modular exponentiation: never construct M_p in this phase. */
static uint64_t trial(unsigned long p,uint64_t limit){
 double t0=now(),last=t0;
 for(uint64_t k=1;k<=limit&&!interrupted;k++){
  if(k%4096==0){check_stop();if(interrupted)break;double t=now();if(t-last>=1.0){report_progress("Factoring",k-1,0,limit,t-t0,"k");last=t;}}
  uint64_t q=2*(uint64_t)p*k+1; if(p<64&&q>=((UINT64_C(1)<<p)-1))break;
  unsigned mod=q&7;if(mod!=1&&mod!=7)continue;
  if(pow2mod(p,q)==1)return q;
 }return 0;
}
static int jac(const mpz_t x,const mpz_t N,mpz_t t){mpz_add_ui(t,x,2);if(mpz_jacobi(t,N)!=1)return 0;mpz_sub_ui(t,x,2);return mpz_jacobi(t,N)==-1;}
static unsigned long m_for(unsigned long p){return p/3-1;}
static unsigned long b_for(unsigned long p){return p-2-m_for(p);}
static unsigned k_for(unsigned long p){unsigned long b=b_for(p);return b>5?5:(unsigned)(b-1);}
/* Binary format: magic, p, position, kind, motor, k (u64 LE), fixed width residues, CRC32. */
static void put64(unsigned char *b,uint64_t x){for(int j=0;j<8;j++){b[j]=(unsigned char)x;x>>=8;}}
static uint64_t get64(const unsigned char *b){uint64_t x=0;for(int j=7;j>=0;j--)x=(x<<8)|b[j];return x;}
static int io_write(FILE *f,const void *b,size_t n,uLong *crc){if(fwrite(b,1,n,f)!=n)return 0;*crc=crc32(*crc,b,(uInt)n);return 1;}
static int io_read(FILE *f,void *b,size_t n,uLong *crc){if(fread(b,1,n,f)!=n)return 0;*crc=crc32(*crc,b,(uInt)n);return 1;}
static int write_record(const char *path,unsigned long p,unsigned long pos,int kind,int type,unsigned k,mpz_srcptr x,mpz_srcptr a,mpz_srcptr c){
 size_t bytes=(p+7)/8;unsigned char *buf=alloc(bytes,1),head[48]={0},tail[8];char tmp[4096];if(snprintf(tmp,sizeof(tmp),"%s.tmp",path)>=(int)sizeof(tmp))fail("path too long");FILE *f=fopen(tmp,"wb");if(!f){free(buf);return 0;}
 memcpy(head,"MERS35V1",8);put64(head+8,p);put64(head+16,pos);put64(head+24,kind);put64(head+32,type);put64(head+40,k);uLong crc=crc32(0L,Z_NULL,0);int ok=io_write(f,head,sizeof(head),&crc);mpz_srcptr vals[3]={x,a,c};for(int j=(kind==2?1:0);j<3&&ok;j++){memset(buf,0,bytes);size_t n;mpz_export(buf,&n,-1,1,0,0,vals[j]);ok=n<=bytes&&io_write(f,buf,bytes,&crc);}
 put64(tail,crc);if(ok)ok=fwrite(tail,1,8,f)==8;if(ok)ok=fflush(f)==0;if(ok)ok=fsync(fileno(f))==0;if(fclose(f))ok=0;if(ok)ok=replace_file(tmp,path);if(!ok)unlink(tmp);free(buf);return ok;
}
static int read_record(const char *path,unsigned long *p,unsigned long *pos,int kind,int type,mpz_t x,mpz_t a,mpz_t c){
 FILE *f=fopen(path,"rb");if(!f)return 0;unsigned char head[48],tail[8];uLong crc=crc32(0L,Z_NULL,0);int ok=io_read(f,head,sizeof(head),&crc);uint64_t pp=0,ii=0;if(ok){pp=get64(head+8);ii=get64(head+16);ok=!memcmp(head,"MERS35V1",8)&&pp>=5&&pp<=MAXP&&prime_p(pp)&&(!*p||pp==*p)&&get64(head+24)==(unsigned)kind&&get64(head+32)<=GW_ENGINE&&(type<0||get64(head+32)==(unsigned)type)&&get64(head+40)==k_for(pp)&&ii<=(kind==1?pp-2:kind==3?m_for(pp):0);}
 if(ok){size_t bytes=(pp+7)/8;unsigned char *buf=alloc(bytes,1);mpz_ptr vals[3]={x,a,c};mpz_t N;mpz_init(N);mpz_setbit(N,pp);mpz_sub_ui(N,N,1);for(int j=(kind==2?1:0);j<3&&ok;j++){ok=io_read(f,buf,bytes,&crc);if(ok){mpz_import(vals[j],bytes,-1,1,0,0,buf);ok=mpz_cmp(vals[j],N)<0;}}free(buf);mpz_clear(N);if(ok)ok=fread(tail,1,8,f)==8&&get64(tail)==crc&&fgetc(f)==EOF&&!ferror(f);}
 fclose(f);if(!ok)fail("invalid or incompatible file, or invalid CRC (not overwritten)");*p=pp;*pos=ii;return 1;
}
typedef struct {int motor,threads,bits,fresh;unsigned long checkpoint;uint64_t factors;} Options;
static uint64_t factor_limit(unsigned long p,Options o){return o.factors==UINT64_MAX ? p/200 : o.factors;}
/* 1 = factor found, 0 = none in the searched range, -1 = interrupted. */
static int prefactor(unsigned long p,Options o){
 uint64_t limit=factor_limit(p,o);double t=now();
 printf("M_%lu: trial factoring k=1..%"PRIu64" (%s).\n",p,limit,o.factors==UINT64_MAX?"0.5% of p, rounded down":"custom limit");
 if(limit)printf("nominal maximum q: %"PRIu64"\n",2*(uint64_t)p*limit+1);
 fflush(stdout);
 check_stop();uint64_t q=trial(p,limit);progress_clear();
 printf("Trial factoring time: %.6f s.\n",now()-t);
 if(q){printf("COMPOSITE - FACTOR FOUND: q = %"PRIu64"; k = %"PRIu64"\n",q,(q-1)/(2*(uint64_t)p));printf("2^%lu mod %"PRIu64" = 1; proper divisor confirmed. LL will not start and no certificate will be created.\n",p,q);fflush(stdout);return 1;}
 if(interrupted){puts("Factoring interrupted; LL will not start.");return -1;}
 puts(limit?"No factor in the range (does not prove primality).":"Empty range; no divisors were tested.");fflush(stdout);return 0;
}
static void save_or_fail(const char *path,unsigned long p,unsigned long i,int kind,int motor,mpz_t x,mpz_t a,mpz_t c){if(!write_record(path,p,i,kind,motor,k_for(p),x,a,c))fail("could not save checkpoint");}
/* The same exact Jacobi filter is used on both sides. */
static int jacobi_filter(unsigned long p,const mpz_t a,const mpz_t c){
 mpz_t N,t,h,x;mpz_inits(N,t,h,x,NULL);mpz_setbit(N,p);mpz_sub_ui(N,N,1);
 mpz_set(x,a);int ok=jac(a,N,t);
 for(unsigned j=0;j<k_for(p)&&ok;j++)exact_step(x,t,h,N,p);
 ok=ok&&mpz_cmp(x,c)==0&&mpz_cmp_ui(c,2)!=0;
 mpz_sub_ui(t,N,2);ok=ok&&mpz_cmp(c,t)!=0;
 mpz_clears(N,t,h,x,NULL);return ok;
}
static int filter_report(unsigned long p,const mpz_t a,const mpz_t c){
 puts("STAGE JACOBI: Jacobi filter (exact arithmetic).");fflush(stdout);
 double t=now();int ok=jacobi_filter(p,a,c);
 printf("Jacobi filter k=%u: %s (%.6f s).\n",k_for(p),ok?"OK":"REJECTED",now()-t);fflush(stdout);return ok;
}
static int search(unsigned long p,Options o){
 puts("STAGE PRECHECK: exponent and factors q=2kp+1.");fflush(stdout);
 if(!prime_p(p)){printf("p=%lu: exponent is not prime; M_p composite (p>=4).\n",p);return 0;}
 if(p<=3){printf("M_%lu is prime by direct inspection; no cubic certificate needed.\n",p);return 0;}
 int pf=prefactor(p,o);if(pf)return pf<0?130:0;
 check_stop();if(interrupted){puts("Stopped before LL.");return 130;}
 unsigned long end=p-2,b=b_for(p),m=m_for(p),i=0;unsigned k=k_for(p);
 char path[128],cert[128];snprintf(path,sizeof(path),"M%lu.%s.ckp",p,names[o.motor]);snprintf(cert,sizeof(cert),"M%lu.%s.cert",p,names[o.motor]);
 mpz_t x,a,c;mpz_inits(x,a,c,NULL);mpz_set_ui(x,4);
 if(!o.fresh&&access(path,F_OK)==0){if(!read_record(path,&p,&i,1,o.motor,x,a,c))fail("unreadable checkpoint");printf("Resuming %s at %lu.\n",path,i);}
 else save_or_fail(path,p,0,1,o.motor,x,a,c);
 print_path("Checkpoint: ",path);
 printf("Starting Lucas-Lehmer and certificate capture.\nEngine %s | LL: %lu iterations | construction: %lu | confirmation: %lu.\n",names[o.motor],end,b,m);
 if(i<b)puts("STAGE CONSTRUCTION: creating witnesses a and c (approx. 66%).");
 fflush(stdout);
 Engine e;e_init(&e,o.motor,p,x,o.threads,o.bits);unsigned long start=i;double t0=now(),last=t0,last_progress=t0;unsigned long chunk=p>10000000?16:p>1000000?64:512;
 int filtered=0,ok=0;
 /* Capture at the exact boundary, including after loading an older checkpoint.
    At b the same LL trajectory continues: the last m steps are not duplicated. */
 if(i==b-k)e_get(&e,a);
 if(i==b)e_get(&e,c);
 if(i>=b){ok=filter_report(p,a,c);filtered=1;puts("STAGE CONFIRMATION: final LL segment (approx. 33%).");if(!ok)puts("Filter failed: finishing LL to classify the candidate; this certificate will not be published.");fflush(stdout);}
 while(i<end&&(!interrupted||i%chunk!=0)){
  unsigned long next=i+1;int boundary=next%chunk==0||next==end||next==b-k||next==b;
  e_step(&e,!boundary);i++;
  if(i==b-k)e_get(&e,a);
  if(i==b){progress_clear();e_get(&e,c);ok=filter_report(p,a,c);filtered=1;puts("STAGE CONFIRMATION: final LL segment (approx. 33%).");if(!ok)puts("Filter failed: finishing LL to classify the candidate; this certificate will not be published.");fflush(stdout);}
  if(i%chunk==0||i==end){check_stop();double t=now();if(t-last>=o.checkpoint||i==end||interrupted){e_get(&e,x);save_or_fail(path,p,i,1,o.motor,x,a,c);last=now();}if(t-last_progress>=1.0||i==end){report_progress(i<b?"Construction":"Confirmation",i,start,end,now()-t0,"iter");last_progress=now();}}
 }
 e_get(&e,x);double elapsed=now()-t0;progress_clear();
 printf("Final progress: %lu/%lu (%.2f%%)\n",i,end,100.0*i/end);
 if(interrupted&&i<end){save_or_fail(path,p,i,1,o.motor,x,a,c);print_path("Paused: saved ",path);e_free(&e);mpz_clears(x,a,c,NULL);return 130;}
 printf("Session time: %.3f s; max FFT error %.6f\n",elapsed,e_error(&e));int status=0;
 if(mpz_sgn(x)==0){
  printf("%s\n",approximate(o.motor)?"ZERO FFT/gwnum: PROVISIONAL PRIME. Verify with exact mpn.":"PRIME (exact LL, assuming an intact local checkpoint)");
  if(filtered&&ok){puts("STAGE CERTIFICATE: saving a and c after passing the Jacobi filter.");if(!write_record(cert,p,0,2,o.motor,k,x,a,c))fail("could not save certificate");print_path("Certificate: ",cert);}
  else{puts("No new certificate created: Jacobi not confirmed. Restart with an exact engine.");status=1;}
 }else printf("%s\n",approximate(o.motor)?"NONZERO FFT/gwnum: provisional composite. Confirm using an independent engine.":"COMPOSITE (exact LL)");
 e_free(&e);mpz_clears(x,a,c,NULL);return status;
}
static int verify(const char *cert,Options o){
 unsigned long p=0,i=0;mpz_t x,a,c,aa,cc;mpz_inits(x,a,c,aa,cc,NULL);double begin=now();
 puts("STAGE READING: checking certificate format, exponent, residues and CRC.");fflush(stdout);
 if(!read_record(cert,&p,&i,2,-1,x,a,c))fail("certificate not found");
 unsigned long m=m_for(p);printf("M_%lu | received certificate | %lu confirmation iterations.\n",p,m);
 check_stop();if(interrupted){puts("Verification stopped before Jacobi.");mpz_clears(x,a,c,aa,cc,NULL);return 130;}
 if(!filter_report(p,a,c)){puts("Certificate rejected; this does NOT prove M_p composite.");mpz_clears(x,a,c,aa,cc,NULL);return 1;}
 puts("STAGE CONFIRMATION: shortened verification (approx. 33%).");fflush(stdout);
 char path[4096];if(snprintf(path,sizeof(path),"%s.%s.vckp",cert,names[o.motor])>=(int)sizeof(path))fail("path too long");mpz_set(x,c);
 if(!o.fresh&&access(path,F_OK)==0){if(!read_record(path,&p,&i,3,o.motor,x,aa,cc)||mpz_cmp(a,aa)||mpz_cmp(c,cc))fail("checkpoint does not match certificate");printf("Resuming verification at %lu.\n",i);}
 else save_or_fail(path,p,0,3,o.motor,x,a,c);
 print_path("Checkpoint: ",path);
 Engine e;e_init(&e,o.motor,p,x,o.threads,o.bits);unsigned long start=i,chunk=p>10000000?16:p>1000000?64:512;double t0=now(),last=t0,last_progress=t0;
 while(i<m&&(!interrupted||i%chunk!=0)){unsigned long next=i+1;e_step(&e,next%chunk!=0&&next!=m);i++;if(i%chunk==0||i==m){check_stop();double tnow=now();if(tnow-last>=o.checkpoint||i==m||interrupted){e_get(&e,x);save_or_fail(path,p,i,3,o.motor,x,a,c);last=now();}if(tnow-last_progress>=1.0||i==m){report_progress("Verification",i,start,m,now()-t0,"iter");last_progress=now();}}}
 e_get(&e,x);progress_clear();printf("Final progress: %lu/%lu (%.2f%%)\n",i,m,m?100.0*i/m:100.0);int status=0;
 if(interrupted&&i<m){save_or_fail(path,p,i,3,o.motor,x,a,c);print_path("Verification paused: ",path);status=130;}
 else{printf("%s\n",mpz_sgn(x)?"Certificate not confirmed; this does not imply compositeness.":approximate(o.motor)?"ZERO FFT/gwnum: provisional confirmation":"PRIME PROVEN by the cubic criterion (exact arithmetic; intact local checkpoint).");status=mpz_sgn(x)?1:0;}
 printf("Session time (includes reading/saving): %.4f s; max FFT error %.6f\n",now()-begin,e_error(&e));e_free(&e);mpz_clears(x,a,c,aa,cc,NULL);return status;
}
static int bench(unsigned long p,unsigned long steps,Options o){mpz_t N,seed,ref,out;mpz_inits(N,seed,ref,out,NULL);mpz_setbit(N,p);mpz_sub_ui(N,N,1);gmp_randstate_t rng;gmp_randinit_mt(rng);gmp_randseed_ui(rng,20261130);mpz_urandomm(seed,rng,N);gmp_randclear(rng);printf("p=%lu; %lu iterations from a uniform p-bit residue; FFT threads=%d; bits/digit=%d; not a primality test.\n",p,steps,o.threads,o.bits);int motors[]={GMP,MPN,FFT_ENGINE,GW_ENGINE};for(int j=0;j<4&&!interrupted;j++){
#ifndef WITH_FFT
 if(j==2)continue;
#endif
#ifndef WITH_GWNUM
 if(j==3)continue;
#endif
 int type=motors[j];Engine e;double setup=now();e_init(&e,type,p,seed,o.threads,o.bits);setup=now()-setup;double t=now(),last=t;unsigned long n=0;for(;n<steps&&(!interrupted||n%16!=0);n++){e_step(&e,(n+1)%16!=0&&n+1!=steps);if((n+1)%16==0||n+1==steps){check_stop();double tt=now();if(tt-last>=1.0||n+1==steps){report_progress(names[type],n+1,0,steps,tt-t,"iter");last=tt;}}}t=now()-t;progress_clear();e_get(&e,out);if(interrupted){puts("Benchmark interrupted; incomplete blocks are not compared.");e_free(&e);break;}if(j==0)mpz_set(ref,out);int match=j==0||mpz_cmp(ref,out)==0;printf("%s: %.6f s/iter, %.3f s setup, %lu steps, match=%s, error=%.6f, LL estimate=%.3f h, 35%%=%.3f h\n",names[type],t/fmax(n,1),setup,n,match?"YES":"NO",e_error(&e),t/fmax(n,1)*(p-2)/3600,t/fmax(n,1)*(p-2)*.35/3600);fflush(stdout);e_free(&e);if(!match&&!interrupted)fail("engine results do not match");}mpz_clears(N,seed,ref,out,NULL);return interrupted?130:0;}
static unsigned long num(const char *s,unsigned long min,unsigned long max){char *e;errno=0;unsigned long v=strtoul(s,&e,10);if(errno||!*s||*e||*s=='-'||v<min||v>max)fail("number out of range");return v;}
static void usage(const char *name){printf("Mersenne66 %s\n  %s search p [p ...] [options]\n  %s verify file.cert [options]\n  %s benchmark p steps [options]\n  %s factor p [--factors K]\nOptions: --engine mpn|gmp|fft|gwnum --threads N --bits 8..15 --checkpoint SECONDS --factors K --gw-larger 0..3 --fresh|--resume [--progress]\nDefault factoring: k <= floor(p/200), i.e. 0.5%% of p.\nVerification starts from scratch unless --resume is used (own checkpoints only).\nNo arguments: interactive candidate menu. Exact mpn by default; FFT and gwnum are numerical; confirm with an exact engine.\n",VERSION,name,name,name,name);}
int main(int argc,char **argv){signal(SIGINT,stop_signal);signal(SIGTERM,stop_signal);
#ifdef _WIN32
 signal(SIGBREAK,stop_signal);
#endif
 Options o={.motor=MPN,.threads=1,.bits=13,.fresh=argc>1&&!strcmp(argv[1],"verify"),.checkpoint=60,.factors=UINT64_MAX};if(argc==1){usage(argv[0]);char line[128];while(!interrupted){printf("\nCandidate exponent (0 = exit): ");fflush(stdout);if(!fgets(line,sizeof(line),stdin))break;line[strcspn(line,"\r\n")]=0;if(!strcmp(line,"0"))break;unsigned long p=num(line,2,MAXP);int r=search(p,o);if(r==130)return r;}return 0;}if(!strcmp(argv[1],"--help")||!strcmp(argv[1],"-h")){usage(argv[0]);return 0;}char **pos=alloc(argc,sizeof(char*));int n=0;for(int j=2;j<argc;j++){char *s=argv[j];if(!strcmp(s,"--progress")){progress_events=1;continue;}if(!strcmp(s,"--fresh")){o.fresh=1;continue;}if(!strcmp(s,"--resume")){o.fresh=0;continue;}if(strncmp(s,"--",2)){pos[n++]=s;continue;}if(j+1>=argc)fail("missing option value");char *v=argv[++j];if(!strcmp(s,"--stop-file")){stop_file=v;}else if(!strcmp(s,"--engine")){if(!strcmp(v,"mpn"))o.motor=MPN;else if(!strcmp(v,"gmp"))o.motor=GMP;else if(!strcmp(v,"fft"))o.motor=FFT_ENGINE;else if(!strcmp(v,"gwnum"))o.motor=GW_ENGINE;else fail("unknown engine");}else if(!strcmp(s,"--gw-larger")){
#ifdef WITH_GWNUM
 gw_larger=num(v,0,3);
#else
 fail("--gw-larger requires make gwnum");
#endif
 }else if(!strcmp(s,"--threads"))o.threads=num(v,1,64);else if(!strcmp(s,"--bits"))o.bits=num(v,8,15);else if(!strcmp(s,"--checkpoint"))o.checkpoint=num(v,1,86400);else if(!strcmp(s,"--factors"))o.factors=num(v,0,1000000000);else fail("unknown option");}
#ifndef WITH_FFT
 if(o.motor==FFT_ENGINE)fail("FFT not compiled; run make fft");
#endif

#ifndef WITH_GWNUM
 if(o.motor==GW_ENGINE)fail("gwnum not compiled; run make gwnum");
#endif
 int result=0;if(!strcmp(argv[1],"search")&&n){for(int j=0;j<n&&!interrupted;j++){result=search(num(pos[j],2,MAXP),o);if(result)break;}}else if(!strcmp(argv[1],"factor")&&n==1){unsigned long p=num(pos[0],2,MAXP);if(!prime_p(p))printf("p=%lu: exponent is not prime; M_p composite.\n",p);else if(p<=3)printf("M_%lu is prime by direct inspection.\n",p);else if(prefactor(p,o)<0)result=130;}else if(!strcmp(argv[1],"verify")&&n==1)result=verify(pos[0],o);else if(!strcmp(argv[1],"benchmark")&&n==2)result=bench(num(pos[0],5,MAXP),num(pos[1],1,100000000),o);else{usage(argv[0]);result=2;}free(pos);return result;}
