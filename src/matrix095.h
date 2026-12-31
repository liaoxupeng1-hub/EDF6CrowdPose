#pragma once
// Included from proxy immediately before proxy_pack.h. Input lists belong to one call.
// No change to callbacks or writeback. Failed runs are private scratch only.
namespace matrix95 {
static bool enabled=false;
static std::atomic<bool> witnessed{};
static bool family(){
    unsigned a,b,c,d;
    if(!__get_cpuid(0,&a,&b,&c,&d)||b!=0x68747541u||d!=0x69746e65u||c!=0x444d4163u)return false;
    return __get_cpuid(1,&a,&b,&c,&d)&&((a>>8)&15u)==15u&&((a>>20)&255u)==11u;
}
#pragma GCC push_options
#pragma GCC target("avx512f,no-fma")
static inline __m512 mul(__m512 a,__m512 b){
    __m512 v;asm("vmulps %2,%1,%0":"=v"(v):"v"(a),"v"(b));return v;
}
static inline __m512 add(__m512 a,__m512 b){
    __m512 v;asm("vaddps %2,%1,%0":"=v"(v):"v"(a),"v"(b));return v;
}
static inline __m512 product(const Input& in){
    const auto m=_mm512_loadu_ps(in.local);
    auto x=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(in.world));
    auto y=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(in.world+4));
    auto z=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(in.world+8));
    auto w=_mm512_maskz_broadcast_f32x4(0xffff,_mm_loadu_ps(in.world+12));
    auto sum=add(mul(_mm512_maskz_permute_ps(0xffff,m,85),y),
                 mul(_mm512_maskz_permute_ps(0xffff,m,0),x));
    sum=add(sum,mul(_mm512_maskz_permute_ps(0xffff,m,170),z));
    return add(sum,mul(_mm512_maskz_permute_ps(0xffff,m,255),w));
}
struct Vec16 {__m512 x,y,z,w;};
template<int k> static inline __m512 pick(__m512 a,__m512 b){
    return _mm512_maskz_shuffle_f32x4(0xffff,a,b,k);
}
// Transpose the four 128-bit rows of each of four matrices.
static inline Vec16 regroup(__m512 a,__m512 b,__m512 c,__m512 d){
    const auto l=pick<0x44>(a,b),r=pick<0xee>(a,b),s=pick<0x44>(c,d),t=pick<0xee>(c,d);
    return {pick<0x88>(l,s),pick<0xdd>(l,s),pick<0x88>(r,t),pick<0xdd>(r,t)};
}
static inline Vec16 transpose(Vec16 v){
    auto p=_mm512_maskz_unpacklo_ps(0xffff,v.x,v.y),q=_mm512_maskz_unpackhi_ps(0xffff,v.x,v.y);
    auto r=_mm512_maskz_unpacklo_ps(0xffff,v.z,v.w),s=_mm512_maskz_unpackhi_ps(0xffff,v.z,v.w);
    return {_mm512_maskz_shuffle_ps(0xffff,p,r,0x44),_mm512_maskz_shuffle_ps(0xffff,p,r,0xee),
            _mm512_maskz_shuffle_ps(0xffff,q,s,0x44),_mm512_maskz_shuffle_ps(0xffff,q,s,0xee)};
}
static inline bool unit(Vec16& v){
    const auto d=add(add(v.y*v.y,v.x*v.x),v.z*v.z);
    const auto ok=_mm512_cmp_ps_mask(d,_mm512_setzero_ps(),_CMP_GT_OQ);
    if(_mm512_mask_cmp_ps_mask(ok,d,_mm512_set1_ps(FLT_MAX),_CMP_LE_OQ)!=0xffff)return false;
    const auto len=_mm512_maskz_sqrt_ps(0xffff,d);
    v.x/=len;v.y/=len;v.z/=len;
    return true;
}
static inline Vec16 cross16(Vec16 a,Vec16 b,__m512 w){
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x,w};
}
static inline Vec16 read4(const Input* p){
    return regroup(product(p[0]),product(p[1]),product(p[2]),product(p[3]));
}
static inline void write4(Matrix* p,__m512 x,__m512 y,__m512 z,__m512 t){
    auto a=regroup(x,y,z,t);
    _mm512_storeu_ps(p->v,a.x);_mm512_storeu_ps(p[1].v,a.y);
    _mm512_storeu_ps(p[2].v,a.z);_mm512_storeu_ps(p[3].v,a.w);
}
static __attribute__((noinline)) bool full(const Input* p,Matrix* m){
    const auto a=read4(p),b=read4(p+4),c=read4(p+8),d=read4(p+12);
    auto x=transpose({a.x,b.x,c.x,d.x}),z=transpose({a.z,b.z,c.z,d.z});
    if(!unit(x))return false;
    auto y=cross16(z,x,transpose({a.y,b.y,c.y,d.y}).w);
    if(!unit(y))return false;
    z=cross16(x,y,z.w);
    if(!unit(z))return false;
    x=transpose(x);y=transpose(y);z=transpose(z);
    write4(m,x.x,y.x,z.x,a.w);write4(m+4,x.y,y.y,z.y,b.w);
    write4(m+8,x.z,y.z,z.z,c.w);write4(m+12,x.w,y.w,z.w,d.w);
    return true;
}
#pragma GCC pop_options
}