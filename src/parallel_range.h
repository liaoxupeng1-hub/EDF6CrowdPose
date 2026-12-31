#pragma once
// The engine already splits these arrays across workers. Keep the native
// worker loop, event protocol and join. Only its unit of work is coarser.
// Each callback specializes the remainder, so no pointer to the dispatch
// stack, cross-batch descriptor, shared length, or extra barrier is needed.
namespace ranges {
using crowd::Job;
using crowd::Publish;
constexpr u32 scene=0x118fc00,anim=0x116f610;
static bool pairs=false;
#include "worker_count083.h"
struct Plan { Job fn; int units; };
template<u32 Target,int K,int R,bool Share=false>
static void claim(void* records,int unit,int count){
    // The native claimant always passes count=1. Leading groups receive
    // one extra item each; any contiguous subrange maps exactly.
    int end=unit+count;
    int first=unit*K+(unit<R?unit:R);
    int last=end*K+(end<R?end:R);
    if constexpr(Share)meter::tally(last-first);
    Job(base+Target)(records,first,last-first);
}
template<u32 Target> static Plan plan(int n,int threads){
    const Job raw=Job(base+Target);
    if(threads<2||threads>128||n<256||n>1048576)return {raw,n};
    // Only the sampled animation pool gets a counting callback. Use the
    // exact same number of claims, including odd remainders, in both arms.
    const bool sampled=Target==anim&&meter::observable(n,threads)&&meter::policy==meter::Policy::share;
    // Aim for at least 16 separately claimable groups per participant.
    // Do not starve smaller queues or short bursts.
    if(n>=1024 && n>=64*(threads+1)){
        static constexpr Job chunks[]={
            claim<Target,4,0>,claim<Target,4,1>,claim<Target,4,2>,claim<Target,4,3>};
        if constexpr(Target==anim)if(sampled){
            static constexpr Job measured[]={
                claim<Target,4,0,true>,claim<Target,4,1,true>,claim<Target,4,2,true>,claim<Target,4,3,true>};
            return {measured[n%4],n/4};
        }
        return {chunks[n%4],n/4};
    }
    // Medium animation queues often stay just below the original 512
    // record threshold on the 15-worker pool. Keep at least 8 units per
    // participant. This policy never affects scene callbacks or Havok.
    if constexpr(Target==anim){
        if(sampled){
            if(n<512&&!pairs)return {claim<Target,1,0,true>,n};
            return {n%2?claim<Target,2,1,true>:claim<Target,2,0,true>,n/2};
        }
        if(meter::applies(n,threads)){
            if(meter::enabled&&meter::policy==meter::Policy::old)return {raw,n};
            return {n%2?claim<Target,2,1>:claim<Target,2,0>,n/2};
        }
    }
    if(n>=32*(threads+1))
        return {n%2?claim<Target,2,1>:claim<Target,2,0>,n/2};
    return {raw,n};
}
static void dispatch(u8* pool,Job job,ptr records,int n){
    if(!records || n<256 || n>1048576 ||
       (job!=Job(base+anim)&&job!=Job(base+scene)))
        return crowd::dispatch(pool,job,records,n);
    const auto threads=get<u64>(pool,24);
    if(threads<2 || threads>128)return crowd::dispatch(pool,job,records,n);
    bool animation=job==Job(base+anim);
    Plan p=animation?plan<anim>(n,int(threads)):plan<scene>(n,int(threads));
    if(p.fn==job)return crowd::dispatch(pool,job,records,n);
    if(p.units==n){
        // Ungrouped, measured animation, when SceneWake is off or declined.
        // Mirror crowd::dispatch: publish first and only claim the helper
        // after the fresh pool fields match. Never pre-claim the helper here.
        Publish(base+0x65e90)(pool,p.fn,records,n);
        auto count=get<u64>(pool,24);
        if(count<2||count>128||get<ptr>(pool,32)!=records||
           get<int>(pool,40)!=n||get<Job>(pool,48)!=p.fn||
           crowd::engaged.test_and_set(std::memory_order_acquire))return;
        crowd::help(pool,p.fn,records,n);
        crowd::engaged.clear(std::memory_order_release);
        return;
    }
    if(crowd::engaged.test_and_set(std::memory_order_acquire))
        return crowd::dispatch(pool,job,records,n);
    Publish(base+0x65e90)(pool,p.fn,records,p.units);
    if(get<u64>(pool,24)==threads && get<ptr>(pool,32)==records &&
       get<int>(pool,40)==p.units && get<Job>(pool,48)==p.fn)
        crowd::help(pool,p.fn,records,p.units);
    crowd::engaged.clear(std::memory_order_release);
    if(logging)usage::once(animation?usage::animation:usage::scene,u32(n));
}
}
