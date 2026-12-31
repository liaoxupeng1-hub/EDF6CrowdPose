#pragma once
// Optional, only the local box conversion inside the native node finish.
// Caller supplies three adjacent, non-overlapping fields in the same node.
namespace proxyBox {
constexpr u32 site=0x109c09;
static bool valid(){
    constexpr u8 mask[]={0xff,0xff,0xff,0x7f};
    return crowd::sig(0x109b80,531,0x87a061)&&crowd::sig(0x652f0,247,0x0687fd48)&&
           match(0x1c36a90,mask,sizeof mask);
}
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
// Shared expression for ProxyBox and the inlined NodeFinish conversion.
// Only used for the three distinct adjacent fields of a single node.
struct Converted { __m128 center,extent; };
static inline Converted convert(const float* in,const float* m){
    const auto x=_mm_loadu_ps(m),y=_mm_loadu_ps(m+4),z=_mm_loadu_ps(m+8);
    const auto mask=_mm_castsi128_ps(_mm_setr_epi32(0x7fffffff,0x7fffffff,0x7fffffff,0));
    // Mask W before addition. Native reduces only XYZ and sets extent.w to 1.
    auto ey=_mm_and_ps(timesV(_mm_set1_ps(in[5]),y),mask);
    auto ex=_mm_and_ps(timesV(_mm_set1_ps(in[4]),x),mask);
    auto ez=_mm_and_ps(timesV(_mm_set1_ps(in[6]),z),mask);
    auto e=plusV(plusV(ey,ex),ez);
    auto extent=_mm_blend_ps(e,_mm_set1_ps(1.f),8);
    auto xy=plusV(timesV(_mm_set1_ps(in[1]),y),timesV(_mm_set1_ps(in[0]),x));
    auto xyz=plusV(xy,timesV(_mm_set1_ps(in[2]),z));
    return {plusV(xyz,timesV(_mm_set1_ps(in[3]),_mm_loadu_ps(m+12))),extent};
}
static inline void publish(float* out,const Converted& box){
    _mm_storeu_ps(out+4,box.extent);
    _mm_storeu_ps(out,box.center);
}
static __attribute__((noinline)) void transform(float* out,const float* in,const float* m){
    publish(out,convert(in,m));
}
#pragma GCC pop_options
}
