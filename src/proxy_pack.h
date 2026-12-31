#pragma once
// Included in namespace proxy. Only process one object's validated list.
// No game data writes until every active lane is valid. On failure the caller
// discards the ENTIRE scratch batch and restores the entry MXCSR.
static bool packEnabled=false;
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
namespace pack {
using namespace eight;
static inline bool pair(Matrix* m){
    // Independent chains share the core's execution units. Keep the axis
    // dependency order and exact division/sqrt within each group.
    __m256 wx,wy,wz,wu,wv,ww;
    Axes x=getAxes(m,0,wx),z=getAxes(m,8,wz);
    Axes u=getAxes(m+8,0,wu),w=getAxes(m+8,8,ww);
    if(!normalize(x)||!normalize(u))return false;
    Axes y=cross8(z,x),v=cross8(w,u);
    if(!normalize(y)||!normalize(v))return false;
    z=cross8(x,y);w=cross8(u,v);
    if(!normalize(z)||!normalize(w))return false;
    getAxes(m,4,wy);getAxes(m+8,4,wv);
    putAxes(m,0,x,wx);putAxes(m,4,y,wy);putAxes(m,8,z,wz);
    putAxes(m+8,0,u,wu);putAxes(m+8,4,v,wv);putAxes(m+8,8,w,ww);
    return true;
}
static inline bool evaluate(const Input* in,Matrix* m,int n){
    if(repeat::candidate(in,n))return repeat::compact(in,m,n);
    // Only one exact 16-wide block. Preserve repeat detection, padded tails,
    // all-or-nothing commit and the caller's MXCSR restoration on failure.
    if(matrix95::enabled&&unsigned(n-16)<=6u){
        if(!matrix95::full(in,m))return false;
        if(logging&&!matrix95::witnessed.load(std::memory_order_relaxed)&&
           !matrix95::witnessed.exchange(true,std::memory_order_relaxed)){
            auto env=_mm_getcsr();auto e=GetLastError();
            logline("USED ProxyRows16 block group=",u32(n),true);
            _mm_setcsr(env);SetLastError(e);
        }
        in+=16;m+=16;n-=16;
    }
    while(n>=16){
        for(int j=0;j<16;++j)compose(in[j],m[j]);
        if(!pair(m))return false;
        in+=16;m+=16;n-=16;
    }
    if(n>=8){
        for(int j=0;j<8;++j)compose(in[j],m[j]);
        if(!normalize8(m))return false;
        in+=8;m+=8;n-=8;
    }
    if(n>=5&&wideTail){
        // The private batch is padded to a multiple of 8. Its inputs
        // end at n. Copy the fifth real result, never read in[n].
        for(int j=0;j<n;++j)compose(in[j],m[j]);
        for(int j=n;j<8;++j)m[j]=m[4];
        if(!normalize8(m))return false;
        if(logging&&!usage::seen[usage::tail].load(std::memory_order_relaxed)){
            const auto after=_mm_getcsr();
            usage::once(usage::tail,u32(n));
            _mm_setcsr(after);
        }
        return true;
    }
    return !n||compute(in,m,n);
}
static __attribute__((noinline)) bool run(const Input* in,Matrix* m,u8* const* dst,int n){
    if(!evaluate(in,m,n))return false;
    // Duplicated destinations are legal. Later nodes keep priority.
    // The native destination may be 16-byte aligned, never assume 32.
    for(int i=0;i<n;++i){
        _mm256_storeu_ps((float*)(dst[i]+96),_mm256_load_ps(m[i].v));
        _mm256_storeu_ps((float*)(dst[i]+128),_mm256_load_ps(m[i].v+8));
    }
#ifdef FIXTURE
    octets+=n/8;
#endif
    return true;
}
}
#pragma GCC pop_options
