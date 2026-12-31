#pragma once
#include <excpt.h>
// GiantAnt's own grab/contact query. Never patch a shared Havok filter,
// alter the broadphase array or cache an owner past the synchronous call.
namespace ant {
constexpr u32 entry=0x40b1cd, query=0x6ca4af, table=0x20b2978, systemPtr=0x20b2958;
constexpr u32 antVT=0x17bb798, minBatch=16, limit=4096;
using Step=void(*)(u8*,u8*,u8*,u8*,u8*);
using Collect=void(*)(u8*,u8*,u8*,const u32*,u32);
using Body=u8*(*)(u8*,u32);
using Owner=u8*(*)(u8*);
struct Range {u32 r,n,h;};
constexpr Range signatures[]={
    {0x40b18a,72,0xf4319ca3},{0x6ca190,1936,0xfeedd842},
    {0x6c9840,213,0x75b3feb1},{0x406172,70,0xbb58ccc0},{0x40605d,10,0x7839b606},
    {0x108310,814,0xcc94a3bb},{0x11aa270,743,0xf663728c},
    {0x11ad2e0,96,0x8283f767},{0x108200,89,0x826678c0},
    {0x5e0880,128,0x3dc8de65},{0x5e0f20,350,0x037a8b8a},
    {0x12da7aa,6,0xc5f09dce},{0x11a6b60,80,0x2f93849b}
};
static bool valid(){
    for(auto s:signatures)if(!crowd::sig(s.r,s.n,s.h))return false;
    return get<ptr>(base,antVT-8)==base+0x1c6d988 &&
           get<ptr>(base,antVT+40)==base+0x40ae80 &&
           get<ptr>(base,antVT+56)==base+0x40a5c0 &&
           get<u32>(base,0x1c6d988+4)==0 &&
           get<u32>(base,0x1c6d988+12)==0x2039d60 &&
           match(0x2039d70,(const u8*)".?AVGiantAnt@@",15);
}
struct Scope {
    u8* controller;u8* origin;bool busy;
    bool baseline=false;
    bool queried=false;
    u64 start=0;
    u32 omitted=0;
};
struct Observation {u64 samples,ids,ns;};
struct Meter {
    u64 at,ticks,queries,raw,batches,cut;
    u32 peak;
    Observation sample[3][2];
    Observation controller;
    Observation stepCost[2];
    Observation pipeline[3][2];
    Observation ownerCost[2][2];
    u64 gatherCalls,groups,early;
};
struct Thread {Scope* active;Meter meter;u32 nextQuery,nextStep,nextPipeline,nextOwner;};
static bool sample=false,comparePipeline=false,ownerSample=false,stepProbe=false;
static inline bool select(u32& seed,u32 bits){
    // Local sequence, independent of gameplay RNG and of the other sampler.
    if(!seed)seed=0x51cc903bU;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    return (seed&bits)==0;
}
static u64 clockTicks(){
    LARGE_INTEGER t;QueryPerformanceCounter(&t);return u64(t.QuadPart);
}
static void record(Observation& o,u64 start,u64 ids){
    auto delta=clockTicks()-start;
    LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
    ++o.samples;o.ids+=ids;o.ns+=u64(double(delta)*(1.e9/hz.QuadPart));
}
static thread_local Thread local{};
static std::atomic<bool> stopped{};
static std::atomic<bool> firstCut{},seenQuery{};
static inline bool aligned(const void* p){
    uintptr_t a=uintptr_t(p);
    return a>=65536 && a<=0x7fffffff0000ULL && !(a&7);
}
// Only the actual same-team entry, with both dimensions in range.
// The native comparison at 6CA557 accepts relation 2. Unknown custom
// relation values and sentinel teams must remain on the original path.
static bool rejects(int team){
    if(unsigned(team)>=64)return false;
    const auto t=get<const u8*>(base,table);
    if(!aligned(t))return false;
    const auto rows=get<const u8*>(t,0x38);
    auto n=get<u64>(t,0x48);
    if(!aligned(rows)||n>64||unsigned(team)>=n)return false;
    const auto row=rows+team*56;
    auto rel=get<const u8*>(row,0x18);
    auto width=get<u64>(row,0x28);
    if(!rel||width>64||unsigned(team)>=width)return false;
    int v=get<int>(rel,team*4);
    return v==0 || v==1;
}
static bool liveAnt(const u8* obj){
    if(!aligned(obj)||get<const u8*>(obj,0)!=base+antVT)return false;
    if(get<const u8*>(obj,0x28)!=obj || obj[0x2e8])return false;
    auto weak=get<const u8*>(obj,0x30);
    return aligned(weak)&&__atomic_load_n(reinterpret_cast<const int*>(weak+8),__ATOMIC_ACQUIRE)>0;
}
struct Request {
    u8* world;
    u8* controller;
    const u32* ids;
    u32 n;
    u32* keep;
    bool* used;
};
#include "ant_batch.h"
static __attribute__((noinline,noclone)) int compact(const Request* req){
    auto self=get<u8*>(req->controller,0x168);
    if(uintptr_t(self)+0x18a0!=uintptr_t(req->controller) || !liveAnt(self))return req->n;
    auto team=get<int>(self,0x314);
    if(!rejects(team))return req->n;
    if(req->used && req->n>=32){
        batch::View view;
        if(view.open(req->world)){
            *req->used=true;
            int keep=batch::scan(view,*req,team);
            if(keep==int(req->n)||get<int>(self,0x314)!=team||!rejects(team))return req->n;
            return keep;
        }
    }
    auto find=Body(base+0x11ad2e0);
    auto owner=Owner(base+0x108200);
    u32 k=0;
    for(u32 i=0;i<req->n;i++){
        const u32 id=req->ids[i];
        auto body=find(req->world,id);
        bool skip=false;
        // Same full ID including its generation; never use just the low bits.
        if(aligned(body)&&get<u8*>(body,0x100)==req->world&&get<u32>(body,0xf0)==id){
            auto other=owner(body);
            skip=liveAnt(other) && get<int>(other,0x314)==team;
        }
        if(!skip)req->keep[k++]=id;
        // Do not spend the full batch cost on lists with no ant population.
        if(i==7 && k==8)return req->n;
    }
    if(k==req->n||get<int>(self,0x314)!=team||!rejects(team))return req->n;
    return int(k);
}
// The guard covers only additional read-only classification. No game
// query, output allocator, callback or gameplay mutation runs inside it.
extern "C" int antReadFault(EXCEPTION_POINTERS* p,void*){
    auto e=p->ExceptionRecord;
    return e->ExceptionCode==EXCEPTION_ACCESS_VIOLATION && e->NumberParameters>=2 &&
           e->ExceptionInformation[0]==0 ? EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH;
}
using Probe=int(*)(void*);
static __attribute__((noinline,noclone,optimize("O0"))) int checked(const Request* r,Probe extra=nullptr,void* state=nullptr){
    volatile int result=-1;
    __try1(antReadFault)
    result=extra?extra(state):compact(r);
    __except1
    return result;
}
static __attribute__((noinline)) void processBatch(Scope& s,u8* world,u8* out,u8* shape,const u32* ids,u32 n){
    alignas(32) u32 scratch[limit];
    bool used=false;
    Request request{world,s.controller,ids,n,scratch,
        batch::enabled&&!s.baseline&&!batch::fallback.load(std::memory_order_relaxed)?&used:nullptr};
    int kept=checked(&request);
    if(kept<0&&request.used){
        if(!batch::fallback.exchange(true))logline("AntBatch OFF read failure; retry 0.5.1");
        request.used=nullptr;used=false;kept=checked(&request);
    }
    if(logging&&used&&!batch::seen.load(std::memory_order_relaxed)&&!batch::seen.exchange(true))
        logline("USED AntBatch input=",n,true);
    auto raw=Collect(base+0x108310);
    if(kept<0){
        if(!stopped.exchange(true))logline("ANT OFF read failure, native path until restart");
        return raw(world,out,shape,ids,n);
    }
    if(kept>=int(n)||stopped.load(std::memory_order_relaxed))return raw(world,out,shape,ids,n);
    if(logging){
        auto &m=local.meter;
        ++m.batches;m.cut+=n-kept;
        if(!firstCut.load(std::memory_order_relaxed)&&!firstCut.exchange(true))
            logline("USED AntContact first skipped=",n-kept,true);
    }
    // Even the empty case goes through native initialization and resets out.
    raw(world,out,shape,scratch,u32(kept));
}
static void collect(u8* world,u8* out,u8* shape,const u32* ids,u32 n){
    auto raw=Collect(base+0x108310);
    auto s=local.active;
    if(!s||s->busy||stopped.load(std::memory_order_relaxed))return raw(world,out,shape,ids,n);
    struct Elapsed {
        Scope* s; u32 count;
        ~Elapsed(){
            if(s->start){
                auto total=u64(count)+s->omitted;
                int bin=total<64?0:total<256?1:2;
                auto &stats=local.meter.pipeline[bin][s->baseline?0:1];
                record(stats,s->start,total);
                s->start=0;s->baseline=false;
            }
        }
    } timer{s,n};
    if(logging){
        s->queried=true;
        auto &m=local.meter;++m.queries;m.raw+=n;if(m.peak<n)m.peak=n;
        if(!seenQuery.load(std::memory_order_relaxed)&&!seenQuery.exchange(true))
            logline("ANT first native query ids=",n,true);
    }
    auto c=s->controller;
    if(!ids||n<minBatch||n>limit||!out||!shape||!world||!c||
       uintptr_t(world)!=get<uintptr_t>(base,systemPtr)+16 ||
       ids!=get<const u32*>(c,0xc8)||n!=get<u32>(c,0xd0)||
       memcmp(shape,s->origin,16)||get<u32>(c,0x170)!=get<u32>(shape,20)||
       get<u32>(c,0x160)!=get<u32>(shape,16))return raw(world,out,shape,ids,n);
    s->busy=true;
    struct Clear {Scope* s;~Clear(){s->busy=false;}} reset{s};
    // Sampled requests run exactly once. A random 1/64 is left native,
    // a disjoint 1/64 times the full filter plus the remaining narrow phase.
    if(sample && select(local.nextQuery,31)){
        unsigned variant=(local.nextQuery>>5)&1;
        auto start=clockTicks();
        if(variant)processBatch(*s,world,out,shape,ids,n);
        else raw(world,out,shape,ids,n);
        record(local.meter.sample[n<64?0:n<256?1:2][variant],start,n);
    }else processBatch(*s,world,out,shape,ids,n);
}
static void count(){
    auto &m=local.meter;
    if(!m.at)m.at=GetTickCount64();
    if((++m.ticks&255)!=0)return;
    auto now=GetTickCount64();
    if(now-m.at<5000)return;
    char b[208];
    std::snprintf(b,sizeof b,"ANT tid=%lu up=%llu span=%llu steps=%llu queries=%llu ids=%llu peak=%lu reduced=%llu skipped=%llu",
        GetCurrentThreadId(),now,now-m.at,m.ticks,m.queries,m.raw,m.peak,m.batches,m.cut);
    logline(b);
    if(stepProbe){
        auto &a=m.stepCost[0],&z=m.stepCost[1];
        std::snprintf(b,sizeof b,"ANT_COST tid=%lu up=%llu quiet=%llu,%llu contact=%llu,%llu",
            GetCurrentThreadId(),now,a.samples,a.ns,z.samples,z.ns);
        logline(b);
    }
    if(m.gatherCalls){
        std::snprintf(b,sizeof b,"GATHER tid=%lu up=%llu queries=%llu omittedGroups=%llu omittedIDs=%llu",
                      GetCurrentThreadId(),now,m.gatherCalls,m.groups,m.early);
        logline(b);
    }
    if(ownerSample)for(int size=0;size<2;size++){
        auto &a=m.ownerCost[size][0],&z=m.ownerCost[size][1];
        if(!a.samples&&!z.samples)continue;
        std::snprintf(b,sizeof b,"OWNER tid=%lu up=%llu bin=%d old=%llu,%llu,%llu new=%llu,%llu,%llu",
            GetCurrentThreadId(),now,size,a.samples,a.ids,a.ns,z.samples,z.ids,z.ns);
        logline(b);
    }
    if(comparePipeline)for(int size=0;size<3;size++){
        auto &a=m.pipeline[size][0],&z=m.pipeline[size][1];
        if(!a.samples&&!z.samples)continue;
        std::snprintf(b,sizeof b,"PIPE tid=%lu up=%llu bin=%d v051=%llu,%llu,%llu v052=%llu,%llu,%llu",
                     GetCurrentThreadId(),now,size,a.samples,a.ids,a.ns,z.samples,z.ids,z.ns);
        logline(b);
    }
    if(sample){
        if(m.controller.samples){
            std::snprintf(b,sizeof b,"ANT STEP tid=%lu up=%llu calls=%llu ns=%llu",
                GetCurrentThreadId(),now,m.controller.samples,m.controller.ns);
            logline(b);
        }
        for(int size=0;size<3;size++){
            auto &a=m.sample[size][0],&z=m.sample[size][1];
            if(!a.samples&&!z.samples)continue;
            std::snprintf(b,sizeof b,"ANT TEST tid=%lu up=%llu bin=%d native=%llu,%llu,%llu filter=%llu,%llu,%llu",
                GetCurrentThreadId(),now,size,a.samples,a.ids,a.ns,z.samples,z.ids,z.ns);
            logline(b);
        }
    }
    m={};m.at=now;
}
static void step(u8* c,u8* origin,u8* mat,u8* v,u8* dt){
    Scope active{c,origin,false};
    struct Clear {Scope* saved;~Clear(){local.active=saved;}} reset{local.active};
    local.active=active.controller&&origin?&active:nullptr;
    // Inclusive controller time. A query returning no IDs is still a query.
    const bool timed=sample&&select(local.nextStep,127);
    const bool split=stepProbe&&!reset.saved&&select(local.nextStep,255);
    const u64 start=(timed||split)?clockTicks():0;
    Step(base+0x6ca190)(c,origin,mat,v,dt);
    if(timed)record(local.meter.controller,start,0);
    if(split)record(local.meter.stepCost[active.queried],start,0);
    if(logging)count();
}
}
