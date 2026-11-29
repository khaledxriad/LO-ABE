/* Native timing of the dominant Encrypt step of LO-ABE for ONE ciphertext component at a given parameter set:
 *   c = B^T s + R^T y  (mod 2^64, 64-bit words; q = 2^k is a power of two, so wrap-around is exact after masking to k bits)
 * with B (n x m) uniform, R (M x m) binary, s uniform, y small. B and R are generated on the fly from a fast PRNG
 * (they are never stored), which is how a streaming implementation would proceed.
 * Build: gcc -O3 -mavx2 -fopenmp -o enc_kernel enc_kernel.c
 * Run:   ./enc_kernel n k m M check|time
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <omp.h>
static inline uint64_t rotl(uint64_t x,int k){return (x<<k)|(x>>(64-k));}
typedef struct {uint64_t s[4];} rng_t;
static inline uint64_t nxt(rng_t*r){uint64_t*s=r->s;uint64_t res=rotl(s[1]*5,7)*9,t=s[1]<<17;s[2]^=s[0];s[3]^=s[1];s[1]^=s[2];s[0]^=s[3];s[2]^=t;s[3]=rotl(s[3],45);return res;}
static void seed(rng_t*r,uint64_t a,uint64_t b){uint64_t z=a*0x9E3779B97F4A7C15ULL^b;for(int i=0;i<4;i++){z+=0x9E3779B97F4A7C15ULL;uint64_t x=z;x=(x^(x>>30))*0xBF58476D1CE4E5B9ULL;x=(x^(x>>27))*0x94D049BB133111EBULL;r->s[i]=x^(x>>31);}}
/* word w of row i of R: deterministic function of (i,w) so that every method sees the same matrix */
static inline uint64_t rbits(uint64_t i,uint64_t w){rng_t r;seed(&r,i,w);return nxt(&r);}
static inline uint64_t bval(uint64_t k,uint64_t j){rng_t r;seed(&r,k+(1ULL<<40),j);return nxt(&r);}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int argc,char**argv){
  long n=atol(argv[1]),k=atol(argv[2]),m=atol(argv[3]),M=atol(argv[4]);int check=!strcmp(argv[5],"check");
  long mw=(m+63)/64; uint64_t mask=(k==64)?~0ULL:((1ULL<<k)-1);
  int64_t*y=malloc(M*8);uint64_t*s=malloc(n*8);rng_t g;seed(&g,1,2);
  for(long i=0;i<M;i++)y[i]=(int64_t)(nxt(&g)%2049)-1024; for(long i=0;i<n;i++)s[i]=nxt(&g)&mask;
  uint64_t*c=calloc(mw*64,8);
  double t0=now();
  #pragma omp parallel
  {
    int T=omp_get_num_threads(),tid=omp_get_thread_num();
    long w0=mw*tid/T,w1=mw*(tid+1)/T;
    /* R^T y : this thread owns words w0..w1 of the column range */
    for(long i=0;i<M;i++){
      uint64_t yi=(uint64_t)y[i];
      for(long w=w0;w<w1;w++){
        uint64_t bits=rbits(i,w); uint64_t*cc=c+w*64;
        for(int b=0;b<64;b++) cc[b]+=yi&(0-((bits>>b)&1));
      }
    }
  }
  double t1=now();
  /* B^T s : n*m multiply-accumulates; B generated per (k, 64-column word) */
  #pragma omp parallel
  {
    int T=omp_get_num_threads(),tid=omp_get_thread_num();
    long w0=mw*tid/T,w1=mw*(tid+1)/T;
    for(long kk=0;kk<n;kk++){
      uint64_t sk=s[kk];
      for(long w=w0;w<w1;w++){
        rng_t r;seed(&r,kk+(1ULL<<40),w);uint64_t*cc=c+w*64;
        for(int b=0;b<64;b++)cc[b]+=sk*nxt(&r);
      }
    }
  }
  double t2=now();
  for(long j=0;j<m;j++)c[j]&=mask;
  uint64_t h=0;for(long j=0;j<m;j++)h=h*1000003ULL^c[j];
  printf("{\"n\":%ld,\"k\":%ld,\"m\":%ld,\"M\":%ld,\"threads\":%d,\"RTy_s\":%.3f,\"BTs_s\":%.3f,\"total_s\":%.3f,\"hash\":\"%016llx\"}\n",n,k,m,M,omp_get_max_threads(),t1-t0,t2-t1,t2-t0,(unsigned long long)h);
  if(check){ /* naive reference, single thread, same matrices */
    uint64_t*d=calloc(m,8);
    for(long i=0;i<M;i++)for(long j=0;j<m;j++){uint64_t bit=(rbits(i,j/64)>>(j%64))&1;if(bit)d[j]+=(uint64_t)y[i];}
    for(long kk=0;kk<n;kk++)for(long j=0;j<m;j++){rng_t r;seed(&r,kk+(1ULL<<40),j/64);uint64_t v=0;for(int b=0;b<=j%64;b++)v=nxt(&r);d[j]+=s[kk]*v;}
    uint64_t hh=0;for(long j=0;j<m;j++){d[j]&=mask;hh=hh*1000003ULL^d[j];}
    printf("naive hash %016llx %s\n",(unsigned long long)hh,hh==h?"MATCH":"MISMATCH");
  }
  return 0;}
