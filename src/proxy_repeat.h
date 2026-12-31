#pragma once
// Included inside proxy. No previous-pose cache. Detect dense runs of
// repeated constraints using the already validated input list of ONE call.
namespace repeat {
static bool enabled;
static std::atomic<bool> seen;
#ifdef FIXTURE
static thread_local unsigned hits;
#endif
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static inline bool same(const float* a,const float* b){
    if(a==b)return true;
    auto d=_mm256_xor_ps(_mm256_loadu_ps(a),_mm256_loadu_ps(b));
    auto t=_mm256_xor_ps(_mm256_loadu_ps(a+8),_mm256_loadu_ps(b+8));
    auto u=_mm256_castps_si256(_mm256_or_ps(d,t));
    return _mm256_testz_si256(u,u)!=0;
}
// Select only exact consecutive runs. Gather the distinct inputs into
// scratch, then expand backwards in the result array before normal commit.
static __attribute__((noinline)) bool compact(const Input* in,Matrix* dst,int n){
    Input distinct[64];
    u8 where[64];
    int used=0;
    for(int i=0;i<n;i++){
        if(!i||in[i].world!=in[i-1].world||!same(in[i].local,in[i-1].local))
            distinct[used++]=in[i];
        where[i]=u8(used-1);
    }
    if(used==n)return eight::run(in,dst,n);
    if(!eight::run(distinct,dst,used))return false;
    for(int i=n-1;i>=0&&where[i]!=i;i--)dst[i]=dst[where[i]];
#ifdef FIXTURE
    hits+=n-used;
#endif
    if(logging&&!seen.load(std::memory_order_relaxed)&&!seen.exchange(true))
        logline("USED ProxyRepeat omitted matrices=",n-used,true);
    return true;
}
static inline bool candidate(const Input* in,int n){
    return enabled&&n>=8&&n<=64&&in[0].world==in[1].world&&in[2].world==in[3].world&&
           same(in[0].local,in[1].local)&&same(in[2].local,in[3].local);
}
static inline bool run(const Input* in,Matrix* dst,int n){
    if(candidate(in,n))return compact(in,dst,n);
    return eight::run(in,dst,n);
}
#pragma GCC pop_options
}
