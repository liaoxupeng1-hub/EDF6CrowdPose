#pragma once
// Included inside nodes. Single-use cache hints for the CURRENT batch.
// The caller owns the address list up to the first callback. Do not retain it.
struct Feed {
    u8* const* targets;
    int count;
    int* arm;
    bool use;
};
static bool bodyHints=false;
static inline void warm(const Feed* f){
    if(!f)return;
    if(f->arm)*f->arm=int(f->use);
    if(!f->use)return;
    for(int i=0;i<f->count;++i){
        const u8* p=f->targets[i];
        const auto a=uintptr_t(p);
        // A matrix at [96,160) was just written. Only inspect the link field
        // if all eight bytes are on the SAME writable page (16-byte alignment).
        // No semantic read through this hint. Inactive nodes can have no body.
        if(((a+16u)^(a+96u))>=4096u)continue;
        const auto link=get<uintptr_t>(p,16);
        if(link<65536u||link>0x7ffffffef000ULL)continue;
        _mm_prefetch(reinterpret_cast<const char*>(link+0xf0),_MM_HINT_T0);
        _mm_prefetch(reinterpret_cast<const char*>(link+0x100),_MM_HINT_T0);
    }
}
namespace flow {
// Test only. Keep the original writer, world update, listeners and join order.
// Measure a separate, sparse arm. No file access or QPC on other world calls.
static bool enabled=false;
constexpr u32 site=0xe5167e;
using Update=void(*)(u8*,u8*,u8*,int,int);
#include "node_branch092.h"
struct Ticket {
    u8* world;
    uintptr_t destination;
    u64 enter,leave;
    unsigned seen;
    bool mismatch;
    u32 id=0;
    unsigned code=0;
    u64 delay=0;
};
struct Totals{
    u64 count,other,uncertain,back,changed,backTicks,preTicks,worldTicks,postTicks;
};
static thread_local Totals sum{};
static thread_local Ticket* pending=nullptr;
static std::atomic<unsigned> watching{};
static inline u64 tick(){
    LARGE_INTEGER q;QueryPerformanceCounter(&q);return u64(q.QuadPart);
}
static __attribute__((noinline)) void sampled(u8* world,u8* dest,u8* rotation,int mode,int flags){
    auto* s=pending;
    if(!s||s->seen)return Update(base+0xdb0660)(world,dest,rotation,mode,flags);
    s->seen=1;
    s->mismatch=s->world!=world||s->destination!=uintptr_t(dest)||mode||flags!=1;
    s->enter=tick();
    if(branch92::enabled&&!s->mismatch&&branch92::take()){
        s->code=branch92::capture(world,dest,s->id);
        s->delay=tick()-s->enter;
    }
    Update(base+0xdb0660)(world,dest,rotation,mode,flags);
    s->leave=tick();
}
static void observe(u8* world,u8* dest,u8* rotation,int mode,int flags){
    if(!watching.load(std::memory_order_relaxed))
        return Update(base+0xdb0660)(world,dest,rotation,mode,flags);
    sampled(world,dest,rotation,mode,flags);
}
static __attribute__((noinline)) void send(Submit fn,u8* world,u32 id,u8* m,double* point){
    auto& t=sum;
    ++t.count;
    if(pending||fn!=Submit(base+shortcut::entry)||get<ptr>(world,0)!=base+shortcut::table){
        ++t.other;return fn(world,id,m,point,1);
    }
    Ticket x{world-24,get<uintptr_t>(world,32)+size_t(id&0xffffffu)*176,0,0,0,false};
    x.id=id;
    pending=&x;
    watching.fetch_add(1,std::memory_order_relaxed);
    struct Reset{
        ~Reset(){pending=nullptr;watching.fetch_sub(1,std::memory_order_relaxed);}
    } reset;
    const auto a=tick();
    fn(world,id,m,point,1);
    const auto b=tick();
    if(x.mismatch||b<a||(x.seen&&(x.enter<a||x.leave<x.enter||x.leave>b||x.delay>x.leave-x.enter))){++t.uncertain;return;}
    if(!x.seen){++t.back;t.backTicks+=b-a;return;}
    const auto pre=x.enter-a,inner=x.leave-x.enter-x.delay,post=b-x.leave;
    ++t.changed;t.preTicks+=pre;t.worldTicks+=inner;t.postTicks+=post;
    if(branch92::enabled){
        auto& z=branch92::bins[x.code];
        ++z.n;z.pre+=pre;z.world+=inner;z.post+=post;z.inspect+=x.delay;
    }
}
static void report(ProbeLog& log,u64 now,u64 hz){
    if(!enabled||!sum.count)return;
    char line[440];
    auto& t=sum;
    snprintf(line,sizeof line,"NODE_WORLD tid=%lu up=%llu hz=%llu n=%llu other=%llu uncertain=%llu back=%llu changed=%llu back_ticks=%llu pre_ticks=%llu world_ticks=%llu post_ticks=%llu",
        GetCurrentThreadId(),now,hz,t.count,t.other,t.uncertain,t.back,t.changed,t.backTicks,t.preTicks,t.worldTicks,t.postTicks);
    log.line(line);t={};
    if(branch92::enabled)branch92::report(log,now,hz);
}
static bool valid(){
    return !submitOpt&&submitValid()&&crowd::sig(site,5,0xaff45407)&&
        crowd::sig(0xdb0660,160,0xb592dbed)&&crowd::sig(0x98bf30,427,0xd8e4be8f)&&
        crowd::sig(0xde96c0,128,0x90ad142c);
}
}
