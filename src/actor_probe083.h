#pragma once
// Test only. Time two separate native dispatch loops. Classify the live table
// that the game itself just loaded. No actor address survives that call.
// Do not count +20, +28, children, animation records or simulated steps
// as interchangeable units.
namespace actorProbe {
using Action=void(*)(u8*,u8*);
using Motor=void(*)(u8*,float);
using Query=void(*)(u8*,u8*,u8*);
constexpr u32 move=0x119925c,update=0x119940a,control=0x4a9238,cast=0x6db403,send=0x4a947b;
enum Type {Ant,AntEX,Spider,SpiderEX,Bee,BeeEX,Dango,Large,Robot,Humanoid,Other,Types};
static constexpr const char* names[]={"ant","ant_ex","spider","spider_ex","bee","bee_ex","dango","dango_large","machine","humanoid","other"};
static Type kind(const u8* vt){
    const auto k=uintptr_t(vt)-uintptr_t(base);
    switch(k){
        case 0x17bb798:return Ant;case 0x17bc648:return AntEX;
        case 0x17be120:return Spider;case 0x17be7e0:return SpiderEX;
        case 0x17bcee0:return Bee;case 0x17bd638:return BeeEX;
        case 0x17bdac0:return Dango;case 0x17afee0:return Large;
        case 0x17cc2a8:case 0x17cc838:case 0x17aa648:case 0x17ab4b0:
        case 0x17ab118:case 0x17ab770:case 0x17ac4b8:case 0x17ada78:
        case 0x17ae088:case 0x17ae968:case 0x17aed50:case 0x17af200:case 0x17af9f8:return Robot;
        case 0x17c4d70:return Humanoid;
        default:return Other;
    }
}
struct Cost {u64 n,ticks;};
enum Phase {motor,adhesion,velocity,pose,proxyBody,phases};
struct Group {
    u64 calls,n,ticks,peak,nested;
    Cost part[phases];
    u64 mode0,mode1,attached,contact,accepted,forward,scoped;
};
struct Ticket {
    Group* g;
    uintptr_t controller;
    int slot;
    bool inMotor,inQuery,inActor;
    int level=0;
    int foot=-1;
};
struct Window {
    u64 last,calls;
    unsigned seed,depth;
    Group bin[2][Types];
    Ticket* current;
};
static thread_local Window local{};
static std::atomic<unsigned> watching{};
static bool requested=false;
static inline Ticket* active(){
    return watching.load(std::memory_order_relaxed)?local.current:nullptr;
}
#include "human084.h"
#include "infantry086.h"
#include "support087.h"
#include "berserker087.h"
static __attribute__((noinline)) void report(Window& w,u64 now){
    const auto csr=_mm_getcsr();auto lastError=GetLastError();
    LARGE_INTEGER hz{};char line[768];
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        ProbeLog log;
        for(int step=0;step<2;++step)for(int i=0;i<Types;++i){
            auto& p=w.bin[step][i];if(!p.calls)continue;
            auto* c=p.part;
            snprintf(line,sizeof line,"ACTOR_TIME tid=%lu up=%llu span=%llu hz=%llu slot=%d species=%s calls=%llu n=%llu ticks=%llu peak=%llu nested=%llu scoped=%llu ctrl=%llu ctrl_ticks=%llu attach=%llu attach_ticks=%llu velocity=%llu velocity_ticks=%llu pose=%llu pose_ticks=%llu proxy=%llu proxy_ticks=%llu mode0=%llu mode1=%llu attached=%llu contact=%llu hits=%llu forward=%llu",
                GetCurrentThreadId(),now,now-w.last,u64(hz.QuadPart),step?40:32,names[i],p.calls,p.n,p.ticks,p.peak,p.nested,p.scoped,
                c[motor].n,c[motor].ticks,c[adhesion].n,c[adhesion].ticks,c[velocity].n,c[velocity].ticks,
                c[pose].n,c[pose].ticks,c[proxyBody].n,c[proxyBody].ticks,p.mode0,p.mode1,p.attached,p.contact,p.accepted,p.forward);
            log.line(line);p={};
        }
        foot86::output(log,now,now-w.last,u64(hz.QuadPart));
        ground87::output(log,now,now-w.last,u64(hz.QuadPart));
        detail84::output(log,now,now-w.last,u64(hz.QuadPart));
        history085::output(log,now,now-w.last,u64(hz.QuadPart));
        w.last=now;w.calls=0;
    }
    _mm_setcsr(csr);SetLastError(lastError);
}
template<int Stage>
static __attribute__((used,noinline)) void observe(u8* self,u8* arg,u8* vt){
    auto fn=get<Action>(vt,Stage?40:32);
    auto& w=local;
    auto& g=w.bin[Stage][kind(vt)];++g.calls;
    if(w.depth){
        ++g.nested;
        struct Resume {Window& w;Ticket* saved;~Resume(){w.current=saved;}} resume{w,w.current};
        w.current=nullptr;
        return fn(self,arg);
    }
    if(!w.last){w.last=GetTickCount64();w.seed=(0x382df671u^GetCurrentThreadId())|1u;}
    ++w.depth;
    struct Leave {Window& w;~Leave(){--w.depth;}} leave{w};
    auto& v=w.seed;v^=v<<13;v^=v>>17;v^=v<<5;
    struct ClearOwner {~ClearOwner(){if constexpr(Stage)detail84::owner=0;}} clear;
    if constexpr(Stage)if(detail84::enabled && &g==&w.bin[1][Humanoid])
        detail84::owner=uintptr_t(self);
    if(v&255u)fn(self,arg);
    else{
        Ticket t{&g,uintptr_t(self)+0xe00,Stage,false,false,false};
        if(targets::window.active&&targets::window.depth==1)++g.scoped;
        struct Reset {
            Window& w;
            ~Reset(){w.current=nullptr;watching.fetch_sub(1,std::memory_order_relaxed);}
        } reset{w};
        if(foot86::observe&&get<u8*>(self,0)==vt)t.foot=foot86::identity(self);
        w.current=&t;watching.fetch_add(1,std::memory_order_relaxed);
        auto start=ant::clockTicks();fn(self,arg);
        auto dt=ant::clockTicks()-start;
        if(t.foot>=0)foot86::root(Stage,t.foot,dt);
        ++g.n;g.ticks+=dt;
        if(dt>g.peak)g.peak=dt;
        if constexpr(Stage)if(detail84::enabled)detail84::sample(g,vt,dt);
    }
    if(!(++w.calls&1023)){
        auto up=GetTickCount64();if(up-w.last>=5000)report(w,up);
    }
}
// Keep the original table in R8. CALL contributes one return word to RSP.
// These tail shims do not modify nonvolatile registers or allocate a frame.
template<int Stage>static __attribute__((naked,noinline)) void entry(){
    if constexpr(Stage==0)
        asm volatile("mov %%rax,%%r8\n\tlea 0x40(%%rsp),%%rdx\n\tjmp %c0"::"i"(observe<0>));
    else asm volatile("mov %%rax,%%r8\n\tmov %%rdi,%%rcx\n\tjmp %c0"::"i"(observe<1>));
}
template<class F>static inline void record(Cost& c,F fn){
    const auto start=ant::clockTicks();fn();c.ticks+=ant::clockTicks()-start;++c.n;
}
static void motion(u8* ctrl,float step){
    auto fn=Motor(base+0x6db200);auto t=active();
    if(!t||t->slot||t->controller!=uintptr_t(ctrl)||t->inMotor)return fn(ctrl,step);
    auto& g=*t->g;
    const auto mode=get<int>(ctrl,0);
    g.mode0+=mode==0;g.mode1+=mode==1;
    g.attached+=ctrl[0x70]!=0;g.contact+=ctrl[0x73]!=0;
    t->inMotor=true;record(g.part[motor],[&]{fn(ctrl,step);});t->inMotor=false;
}
static void attach(u8* world,u8* receiver,u8* request){
    auto fn=Query(base+0x11aa560);auto t=active();
    if(!t||!t->inMotor||t->inQuery||get<uintptr_t>(receiver,0xa0)!=t->controller)
        return fn(world,receiver,request);
    t->inQuery=true;record(t->g->part[adhesion],[&]{fn(world,receiver,request);});
    t->g->accepted+=get<u32>(receiver,12)!=0;t->inQuery=false;
}
static void speed(u8* ctrl,u8* vec){
    auto fn=Action(base+0x6daf80);auto t=active();
    if(!t||t->slot||t->controller!=uintptr_t(ctrl)||t->inMotor||t->inActor)return fn(ctrl,vec);
    t->g->forward+=get<int>(ctrl,0)==1||ctrl[0x70]!=0;
    t->inActor=true;record(t->g->part[velocity],[&]{fn(ctrl,vec);});t->inActor=false;
}
// Count only top-level occurrences of already selected inner pose and
// physical data paths during the sampled root invocation. They are scoped
// timings, not proof of ownership of each referenced subobject.
static void skeleton(u8* obj,const u8* input){
    auto t=active();
    if(!t||!t->slot||t->inActor)return enemyPose::update(obj,input);
    t->inActor=true;record(t->g->part[pose],[&]{enemyPose::update(obj,input);});t->inActor=false;
}
static void physics(u8* state){
    auto t=active();
    if(!t||!t->slot||t->inActor)return proxy::update(state);
    t->inActor=true;record(t->g->part[proxyBody],[&]{proxy::update(state);});t->inActor=false;
}
static bool valid(){
    return crowd::sig(0x1199237,54,0x785a9569)&&crowd::sig(0x11993db,120,0x1c775658)&&
        crowd::sig(0x4a8fd0,1792,0x2940feb1)&&crowd::sig(0x4a96d0,262,0x8a6ca6bb)&&
        crowd::sig(0x6db200,1792,0x6b934040)&&crowd::sig(0x6db900,896,0xd56c1e06)&&
        crowd::sig(0x6daf80,21,0x5028f308)&&crowd::sig(0x11aa560,187,0x54f6b1d9);
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{move,8,(ptr)entry<0>},{update,6,(ptr)entry<1>},{control,5,(ptr)motion},
              {cast,5,(ptr)attach},{send,5,(ptr)speed}};
    return commitEdits(e,5,valid);
}
}
