#pragma once
// Private to the existing NodeFinish path. No physics callback is redirected.
// Only the standard writer's read-only no-change return is eligible.
static bool submitOpt=false;
namespace shortcut {
constexpr u32 table=0x18bc740, entry=0xe51570, compare=0x989580;
static std::atomic<bool> seen{};
static __attribute__((noinline)) void witness(){
    const auto csr=_mm_getcsr();const DWORD last=GetLastError();
    if(!seen.exchange(true,std::memory_order_relaxed))logline("USED NodeSubmit unchanged");
    SetLastError(last);_mm_setcsr(csr);
}
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static __attribute__((always_inline)) inline bool unchanged(u8* writer,Submit fn,u32 id,const float* m){
    if(fn!=Submit(base+entry)||get<u8*>(writer,0)!=base+table)return false;
    const auto slot=id&0xffffffu;
    const auto* pool=get<u8*>(writer,32);
    const auto n=get<u32>(writer,40);
    if(!pool||(uintptr_t(pool)&15)||n>0x1000000u||slot==0xffffffu||slot>=n)return false;
    const auto* b=pool+size_t(slot)*176;
    if(!(b[84]&3)||get<u32>(b,80)!=id)return false;
    // A cheap rejection only, never a positive test. Revalidate the caller
    // and comparator entry bytes in case a later plugin changed the code.
    if(get<u32>(b,0)!=get<u32>((const u8*)m,0)||get<u64>(b,48)!=get<u64>((const u8*)m,48))return false;
    if(get<u64>(base+entry,0)!=0x5541575653dc8b4cULL||
       get<u64>(base+compare,0)!=0x0f00e9afb915280fULL)return false;
    // Allow W to differ only for exactly 0 -> 1 on the translation.
    // Exact finite normal (or +0) matrices only. In this subset the old
    // high part widens exactly, residuals vanish and all deltas are zero.
    // W participates too, to preserve native exception flags.
    const auto* body=(const float*)b;
    auto equal=_mm_setzero_si128(),bad=_mm_setzero_si128();
    const auto negzero=_mm_set1_epi32(int(0x80000000u));
    const auto exp=_mm_set1_epi32(0x7f800000);
    for(int i=0;i<16;i+=4){
        auto src=_mm_loadu_si128((const __m128i*)(m+i));
        auto dst=_mm_loadu_si128((const __m128i*)(body+i));
        if(i==12){
            const auto lift=_mm_and_si128(_mm_cmpeq_epi32(dst,_mm_setzero_si128()),_mm_cmpeq_epi32(src,_mm_set1_epi32(0x3f800000)));
            dst=_mm_or_si128(dst,_mm_and_si128(lift,_mm_set_epi32(0x3f800000,0,0,0)));
        }
        equal=_mm_or_si128(equal,_mm_xor_si128(src,dst));
        const auto signless=_mm_andnot_si128(negzero,src);
        auto denorm=_mm_cmpgt_epi32(_mm_set1_epi32(0x00800000),signless);
        bad=_mm_or_si128(bad,_mm_or_si128(_mm_and_si128(denorm,src),
                          _mm_cmpgt_epi32(signless,_mm_sub_epi32(exp,_mm_set1_epi32(1)))));
    }
    auto all=_mm_or_si128(_mm_or_si128(equal,bad),_mm_loadu_si128((const __m128i*)(body+16)));
    return _mm_testz_si128(all,all)!=0;
}
#pragma GCC pop_options
}
static inline bool submitValid(){
    return imageRange(shortcut::table,0x90)&&get<ptr>(base+shortcut::table,0x88)==base+shortcut::entry &&
        crowd::sig(shortcut::entry,569,0x08420397)&&crowd::sig(shortcut::compare,75,0x715921b2)&&
        crowd::sig(0x1824540,16,0x67156305)&&crowd::sig(0x1c36980,4,0x1795a339)&&
        crowd::sig(0x18bfbe0,8,0x8ca426db);
}
