#pragma once
#include <initializer_list>
#include "swarm_compat.h"
// EDF.dll 678CCB46. The original damage queue lock is held across this
// search. No retained target, ownership change, or deferred damage.
namespace impact {
static bool areaScan=false,shortScan=false;
// Search only within the locked queue, in exact insertion order. Each
// comparison stops before the next row is touched. Do not inspect targets.
static inline u8* ordered(u8* p,u64 n,ptr key){
    while(n>=8){
        if(get<ptr>(p,0)==key)return p;
        if(get<ptr>(p,160)==key)return p+160;
        if(get<ptr>(p,320)==key)return p+320;
        if(get<ptr>(p,480)==key)return p+480;
        if(get<ptr>(p,640)==key)return p+640;
        if(get<ptr>(p,800)==key)return p+800;
        if(get<ptr>(p,960)==key)return p+960;
        if(get<ptr>(p,1120)==key)return p+1120;
        p+=1280;n-=8;
    }
    while(n&&get<ptr>(p,0)!=key){p+=160;--n;}
    return p;
}
constexpr u32 gate=0x542028,ret=0x542fd9;
#include "area080.h"
static bool valid(bool* detected=nullptr){
    return crowd::sig(0x541ff0,1170,0x85778c90)&&
           swarm::collector(detected)&&crowd::sig(0x542da0,1343,0xd254bd73)&&
           crowd::sig(0x50bc0,30,0xe1bead05)&&crowd::sig(0x50be0,36,0x683dc54);
}
#ifdef FIXTURE
static thread_local u64 accelerated=0,skipped=0;
#endif
static inline bool live(const u8* control){
    return __atomic_load_n(reinterpret_cast<const int*>(control+8),__ATOMIC_ACQUIRE)>0;
}
// Original frame: rbp = entry RSP - 0x5f. Return address is at
// rbp+5f. The explosion caller owns a stack queue at caller RSP+90
// and the incoming weak reference at caller RSP+58 (before CALL).
static u8* first(u8* queue,u8* weak,u8* frame){
    auto begin=get<u8*>(queue,8);
    u64 n=get<u64>(queue,24);
    auto end=uintptr_t(begin)+n*160;
    memcpy(frame+0x7f,&end,8);
    if(!n&&areaIndex){
        bool empty=!begin&&!get<u64>(queue,16)&&get<ptr>(frame,0x5f)==base+ret&&
           uintptr_t(queue)==uintptr_t(frame)+0xf7&&uintptr_t(weak)==uintptr_t(frame)+0xbf;
        area080::local.reset(empty?uintptr_t(queue):0);
        if(empty&&area080::telemetry)area080::counts.started.fetch_add(1,std::memory_order_relaxed);
        return begin;
    }
    if(areaIndex&&n<area080::threshold&&area080::local.last)area080::local.reset(0);
    if(!n || (n<8&&!shortScan) || n>65536 || !begin || n>get<u64>(queue,16) ||
       get<ptr>(frame,0x5f)!=base+ret || uintptr_t(queue)!=uintptr_t(frame)+0xf7 ||
       uintptr_t(weak)!=uintptr_t(frame)+0xbf){
        if(areaIndex&&n>=8)area080::local.reset(0);
        return begin;
    }
    auto control=get<u8*>(weak,8);
    auto key=get<ptr>(weak,0);
    // A short queue may be just one target with many parts. Leave the
    // first raw match (including expired/alias entries) entirely native.
    if(n<8&&get<ptr>(begin,0)==key)return begin;
    if(!key || !control || !live(control))return begin;
    // A live, non-null target can only compare equal to the same stored
    // pointer. Even expired or aliasing candidates with that pointer must
    // go through the original lock/compare/merge loop, in the same order.
    u8* cursor=nullptr;
    if(areaIndex&&n>=area080::threshold&&area080::local.stackId==uintptr_t(queue))
        cursor=area080::local.lookup(begin,u32(n),get<u64>(queue,16),key);
    if(!cursor){
        cursor=begin;
        if(areaScan)cursor=ordered(begin,n,key);
        else while(uintptr_t(cursor)!=end && get<ptr>(cursor,0)!=key)cursor+=160;
    }
    if(!live(control))return begin;
#ifdef FIXTURE
    ++accelerated;skipped+=(cursor-begin)/160;
#endif
    return cursor;
}
// Replaces only iteration setup. R14/R15 setup and both real branches
// (merge + insertion) remain in the native function.
static bool encode(u8* bytes,u8* thunk){
    constexpr u8 args[]={0x48,0x89,0xd9,0x4c,0x89,0xea,0x49,0x89,0xe8}; // rbx,r13,rbp
    constexpr u8 back[]={0x48,0x89,0xc6,0x48,0x8b,0x45,0x7f,0x90,0x90};
    memcpy(bytes,args,9);memcpy(bytes+14,back,9);
    return relcall(base+gate+9,thunk,bytes+9);
}
}
