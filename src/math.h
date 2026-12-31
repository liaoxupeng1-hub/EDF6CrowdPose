#pragma once
#include <immintrin.h>
#include <cfloat>
// GCC x64. Explicit order also preserves the first operand's NaN payload.
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
template<class V> static inline V plusV(V a,V b){
    V v;
    asm("vaddps %2,%1,%0":"=x"(v):"x"(a),"x"(b));
    return v;
}
template<class V> static inline V timesV(V a,V b){
    V v;
    asm("vmulps %2,%1,%0":"=x"(v):"x"(a),"x"(b));
    return v;
}
static __attribute__((noinline)) void fuse(u8* sk,const u8* r,float* dst,unsigned n,bool seed)
{
    auto lower=_mm_set1_ps(seed?0.f:FLT_MAX);
    auto upper=_mm_set1_ps(seed?0.0001f:-FLT_MAX);
    const auto sign=_mm_set1_ps(-0.f);
    sk[176]=0;
    for(unsigned j=0;j<n;j++,r+=272,dst+=16){
        auto mat=reinterpret_cast<const float*>(r+176);
        auto a=_mm_loadu_ps(mat), b=_mm_loadu_ps(mat+4);
        auto c=_mm_loadu_ps(mat+8), d=_mm_loadu_ps(mat+12);
        _mm_storeu_ps(dst,a); _mm_storeu_ps(dst+4,b);
        _mm_storeu_ps(dst+8,c); _mm_storeu_ps(dst+12,d);
        if(!r[9])continue;
        const float* off=mat+20;
        auto p=plusV(timesV(_mm_set1_ps(off[0]),a),timesV(_mm_set1_ps(off[1]),b));
        p=plusV(plusV(p,timesV(_mm_set1_ps(off[2]),c)),d);
        auto scale=_mm_max_ps(_mm_loadu_ps(mat+16),_mm_set1_ps(.001f));
        auto x=_mm_andnot_ps(sign,timesV(_mm_permute_ps(scale,0),a));
        auto y=_mm_andnot_ps(sign,timesV(_mm_permute_ps(scale,85),b));
        auto z=_mm_andnot_ps(sign,timesV(_mm_permute_ps(scale,170),c));
        auto e=plusV(plusV(y,x),z);
        lower=_mm_min_ps(lower,_mm_sub_ps(p,e));
        upper=_mm_max_ps(upper,plusV(p,e));
    }
    float half[4],center[4];
    _mm_storeu_ps(half,_mm_mul_ps(_mm_sub_ps(upper,lower),_mm_set1_ps(.5f)));
    _mm_storeu_ps(center,_mm_mul_ps(plusV(upper,lower),_mm_set1_ps(.5f)));
    for(int j=0;j<3;j++)memcpy(sk+112+20*j,half+j,4);
    center[3]=1.f;
    memcpy(sk+160,center,16);
}
static inline __m256 rows2(__m256 v,__m256 p,__m256 q,__m256 r,__m256 s,bool first)
{
    auto xy=plusV(timesV(_mm256_permute_ps(v,85),q),timesV(_mm256_permute_ps(v,0),p));
    auto zw=plusV(timesV(_mm256_permute_ps(v,255),s),timesV(_mm256_permute_ps(v,170),r));
    // The original uses XY + ZW for row zero, ZW + XY for all other rows.
    if(first)return _mm256_blend_ps(plusV(xy,zw),plusV(zw,xy),240);
    return plusV(zw,xy);
}
static __attribute__((noinline)) void skin(const u8* records,const float* pose,float* out,unsigned n)
{
    for(unsigned i=0;i<n;++i,records+=272,pose+=16,out+=12){
        auto m=reinterpret_cast<const float*>(records+48);
        auto p=_mm256_broadcast_ps(reinterpret_cast<const __m128*>(pose));
        auto q=_mm256_broadcast_ps(reinterpret_cast<const __m128*>(pose+4));
        auto r=_mm256_broadcast_ps(reinterpret_cast<const __m128*>(pose+8));
        auto s=_mm256_broadcast_ps(reinterpret_cast<const __m128*>(pose+12));
        auto a=rows2(_mm256_loadu_ps(m),p,q,r,s,true);
        auto b=rows2(_mm256_loadu_ps(m+8),p,q,r,s,false);
        auto u=_mm256_unpacklo_ps(a,b),v=_mm256_unpackhi_ps(a,b);
        auto even=_mm256_castps256_ps128(u),odd=_mm256_extractf128_ps(u,1);
        _mm_storeu_ps(out,_mm_unpacklo_ps(even,odd));
        _mm_storeu_ps(out+4,_mm_unpackhi_ps(even,odd));
        _mm_storeu_ps(out+8,_mm_unpacklo_ps(_mm256_castps256_ps128(v),_mm256_extractf128_ps(v,1)));
    }
}
#pragma GCC pop_options
