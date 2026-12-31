#pragma once
// A private continuation of the already validated proxy fast path. There is
// no edit to the native entry or to physics dispatch. Keep the original
// traversal and every side effect, including rereads after callbacks.
namespace nodes {
static bool enabled=false;
static bool fast=false,probeOn=false;
static bool direct=false,lead=false;

static std::atomic<bool> used{};
static bool valid(){
    return proxyBox::valid() && crowd::sig(0x650e0,27,0x3670610d) &&
        crowd::sig(0x1769300,32,0x80f34105) && crowd::sig(0x1765c30,16,0x39f0ffe5) &&
        crowd::sig(0x1765b90,16,0x8a97f865);
}
using Submit=void(*)(u8*,u32,u8*,double*,int);
#include "node080.h"
#include "node082.h"
#include "nodes_probe.h"
using Invalid=u8(*)(const float*);
using Publish=void(*)(u8*,float*);
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
// One node at a time. Low lanes transform the center, high lanes compute
// the extent with the same operand order. Never speculate past a callback.
static inline proxyBox::Converted paired(const float* in,const float* m){
    const auto v=_mm256_loadu_ps(in);
    const auto mask=_mm256_castsi256_ps(_mm256_setr_epi32(-1,-1,-1,-1,0x7fffffff,0x7fffffff,0x7fffffff,0));
    const auto rows=reinterpret_cast<const __m128*>(m);
    const auto py=_mm256_and_ps(timesV(_mm256_permute_ps(v,85),_mm256_broadcast_ps(rows+1)),mask);
    const auto px=_mm256_and_ps(timesV(_mm256_permute_ps(v,0),_mm256_broadcast_ps(rows)),mask);
    const auto pz=_mm256_and_ps(timesV(_mm256_permute_ps(v,170),_mm256_broadcast_ps(rows+2)),mask);
    const auto sum=plusV(plusV(py,px),pz);
    const auto center=plusV(_mm256_castps256_ps128(sum),timesV(_mm_set1_ps(in[3]),_mm_loadu_ps(m+12)));
    return {center,_mm_blend_ps(_mm256_extractf128_ps(sum,1),_mm_set1_ps(1.f),8)};
}
template<bool Fast,costs::Arm Arm=costs::normal,bool Direct=false,bool Lead=false>
static __attribute__((noinline)) void ordered(u8* group){
    if(!get<ptr>(group,0x68))return;
    u64 begin=0,afterLoop=0,afterActive=0,parts=0,callbacks=0,checked=0,unchanged=0;
    unsigned budget=(!Direct&&submitOpt)?3:0;
    if constexpr(Arm==costs::stages)begin=costs::tick();
    auto head=get<u8*>(group,0xa0);
    auto lo=_mm_load_ps((const float*)(base+0x1769300));
    auto hi=_mm_load_ps((const float*)(base+0x1769310));
    const auto w=_mm_set1_ps(1.f);
    bool any=false;
    alignas(32) double xyz[4];
    for(auto p=get<u8*>(head,0);p!=head;p=get<u8*>(p,0)){
        if(!p[160])continue;
        if constexpr(Direct){
            // Cache hints only. Never use the hinted address to read any
            // field, and always follow the live link AFTER the callback.
            const auto hint=get<uintptr_t>(p,0);
            if(hint!=uintptr_t(head)){
                _mm_prefetch(reinterpret_cast<const char*>(hint),_MM_HINT_T0);
                _mm_prefetch(reinterpret_cast<const char*>(hint+160),_MM_HINT_T0);
            }
        }
        // Scope is one current, active node. p+16 cannot alias the box.
        // The ID and owner occupy [body+240,body+264). Do not move either
        // read across publication if those bytes touch [p+64,p+96).
        u8 *live=nullptr,*link=nullptr;u32 id=0;bool early=false;
        if constexpr(Lead){
            live=get<u8*>(p,16);
            early=uintptr_t(live)+263u-uintptr_t(p+64)>=55u;
            if(early){id=get<u32>(live,240);link=get<u8*>(live,256);}
        }
        auto m=(float*)(p+96);
        auto b=Fast?paired((const float*)(p+32),m):proxyBox::convert((const float*)(p+32),m);
        proxyBox::publish((float*)(p+64),b);
        // The old loop calculates all four lanes, injects center.w before
        // min/max, and stores only xyz of the running bounds. Keep W = 1.
        const auto lower=_mm_blend_ps(_mm_sub_ps(b.center,b.extent),b.center,8);
        const auto upper=_mm_blend_ps(plusV(b.extent,b.center),b.center,8);
        lo=_mm_blend_ps(_mm_min_ps(lo,lower),w,8);
        hi=_mm_blend_ps(_mm_max_ps(hi,upper),w,8);
        auto t=_mm_loadu_ps(m+12);
        if constexpr(Fast)_mm256_store_pd(xyz,_mm256_cvtps_pd(t));
        else {
            _mm_store_pd(xyz,_mm_cvtps_pd(t));
            _mm_store_pd(xyz+2,_mm_cvtps_pd(_mm_shuffle_ps(t,t,0x4e)));
        }
        if constexpr(!Lead)live=get<u8*>(p,16);
        if(!early)link=get<u8*>(live,0x100);
        auto world=get<u8*>(link,0x58)+0x18;
        auto fn=get<Submit>(get<u8*>(world,0),0x88);
        u64 before=0;
        if constexpr(Arm==costs::submits)before=costs::tick();
        if(!early)id=get<u32>(live,0xf0);
        if constexpr(Arm==costs::stages)checked+=(budget!=0);
        if(budget&&shortcut::unchanged(world,fn,id,m)){
            budget=3;
            if constexpr(Arm==costs::stages)++unchanged;
            if(logging&&!shortcut::seen.load(std::memory_order_relaxed))shortcut::witness();
        }else{
            budget-=budget!=0;
            if constexpr(Arm==costs::paths)flow::send(fn,world,id,p+96,xyz);
            else fn(world,id,p+96,xyz,1);
        }
        if constexpr(Arm==costs::submits)callbacks+=costs::tick()-before;
        if constexpr(Arm!=costs::normal)++parts;
        any=true;
    }
    auto owner=get<u8*>(group,0x68);
    if(any){
        if constexpr(Arm==costs::stages)afterLoop=costs::tick();
        Sync(base+0x11b0940)(owner);
        if constexpr(Arm==costs::stages)afterActive=costs::tick();
        alignas(32) float box[8];
        _mm_store_ps(box,lo);
        _mm_store_ps(box+4,hi);
        auto invalid=Invalid(base+0x650e0);
        if(invalid(box)||invalid(box+4)){
            _mm_store_ps(box,_mm_load_ps((const float*)(base+0x1765c30)));
            _mm_store_ps(box+4,_mm_load_ps((const float*)(base+0x1765b90)));
        }
        Publish(base+0xda08e0)(get<u8*>(group,0x78),box);
        // A publication callback may have changed the submitted values.
        memcpy(group+0x80,box,sizeof box);
    }else Sync(base+0x11b1710)(owner);
    group[0xb4]=1;
    if constexpr(Arm==costs::stages||Arm==costs::submits){
        if(any){
            auto& t=costs::local;
            if constexpr(Arm==costs::stages){
                const auto end=costs::tick();
                ++t.groups;t.parts+=parts;t.loopTicks+=afterLoop-begin;
                t.checked+=checked;t.unchanged+=unchanged;
                t.activeTicks+=afterActive-afterLoop;t.publishTicks+=end-afterActive;
            }else{
                ++t.subGroups;t.subParts+=parts;t.submitTicks+=callbacks;
            }
        }
    }
    if(any&&logging&&!used.load(std::memory_order_relaxed)&&!used.exchange(true))
        logline("USED NodeFinish ordered");
}
#pragma GCC pop_options
// One dispatch per group. The direct specialization has no per-body budget,
// comparison or cached function/ID. Preserve callback order and observe any
// changes to the links, transforms or world before the next iteration.
static inline bool spread(u8* group){
    if(!get<ptr>(group,0x68))return false;
    auto head=get<u8*>(group,0xa0);
    auto first=get<u8*>(head,0);
    if(first==head)return false;
    auto next=get<uintptr_t>(first,0);
    // Unsigned distance test for a separation of at least 1 KiB in either
    // direction. No scan, no dereference through the next link.
    return next!=uintptr_t(head)&&next-uintptr_t(first)+1023u>2046u;
}
template<costs::Arm Arm=costs::normal>
static inline void dispatch(u8* group,const Feed* feed=nullptr){
    if(direct&&spread(group)){
        if constexpr(Arm==costs::stages){
            // Split only sparse timing samples. Never submit twice.
            auto& t=costs::local;
            auto& a=t.arm[(t.seed>>11)&1];
            auto groups=t.groups,parts=t.parts,ticks=t.loopTicks;
            if((t.seed>>11)&1)ordered<false,Arm,true>(group);
            else ordered<false,Arm>(group);
            a.groups+=t.groups-groups;a.parts+=t.parts-parts;a.ticks+=t.loopTicks-ticks;
            return;
        }
        if constexpr(Arm!=costs::stages)warm(feed);
        if constexpr(Arm==costs::normal)if(lead)return ordered<false,Arm,true,true>(group);
        return ordered<false,Arm,true>(group);
    }
    if(fast)return ordered<true,Arm>(group);
    ordered<false,Arm>(group);
}
static inline void finishBody(u8* group,const Feed* feed){
    if(enabled&&(_mm_getcsr()&0x1f80)==0x1f80)
        return dispatch(group,feed);
    Sync(base+0x109b80)(group);
}
static inline void finish(u8* group){finishBody(group,nullptr);}
static inline void finishProxy(u8* group,bool outerSample,const Feed* feed=nullptr){
    if(!probeOn||!enabled)return finishBody(group,feed);
    auto& t=costs::local;
    if(t.busy)return finishBody(group,feed);
    const auto arm=outerSample?costs::normal:costs::choose(t);
    if(!outerSample&&arm==costs::normal)return finishBody(group,feed);
    t.busy=true;
    struct Leave {bool& b; ~Leave(){b=false;}} leave{t.busy};
    if(outerSample||(_mm_getcsr()&0x1f80)!=0x1f80)return finishBody(group,feed);
    if(arm==costs::stages)dispatch<costs::stages>(group);
    else if(arm==costs::paths)dispatch<costs::paths>(group,feed);
    else dispatch<costs::submits>(group,feed);
    const auto now=GetTickCount64();
    if(now-t.prev>=5000&&(t.groups||t.subGroups)){
        const auto csr=_mm_getcsr();
        costs::report(t,now);
        _mm_setcsr(csr);
    }
}
}

