#pragma once
namespace aim87 {static void close(u32);}
namespace motion92 {static inline void poll();}
namespace frame94 {static inline void objectBoundary(bool);}
namespace key93 {static inline void poll();}
namespace actorProbe::foot86::ai88 {static void close();}
// Native GameObjectBase full target walk. Index ONLY the traversal order,
// never coordinates, allegiance, availability, weights or the selected target.
// Everything that touches registry nodes runs under the original lock.
namespace targets {
static bool small89=false;
constexpr u32 beginSite=0x11993ce,endSite=0x119945b,findSite=0x54c506;
constexpr int capacity=4096, minSize=32;
using Pass=void(*)(u8*);
using Find=void(*)(u8*,int,u8*);
using Visit=void(*)(u8*,u8*);
#include "heli_bridge088.h"
struct Signature{u32 at,n,h;};
constexpr Signature sigs[]={
    {0x1198fd0,17,0x71e5f6c2},{0x11993ca,24,0x84c2924f},{0x1199457,16,0xbfee23b4},
    {0xdac5b0,3,0x9b77e60d},{0xdb04b0,3,0x9b77e60d},{0x54c4b0,102,0x6acff00e},
    {0x5e0f20,368,0x42a4efa4},{0x54a3b0,244,0xcb44546f},
    {0x5e2cc0,11,0x9daf04be},{0x50bc0,30,0xe1bead05},{0x50be0,36,0x683dc54}
};
static bool valid(){
    for(auto s:sigs)if(!crowd::sig(s.at,s.n,s.h))return false;
    return bridge88::accept(get<ptr>(base,bridge88::slot),true) &&
           get<ptr>(base,0x17d7210)==base+0x5e2cc0;
}
struct Link {u8* node;u8* left;u8* right;};
struct Index {
    u8* sentinel;
    u32 size;
    Link shape[capacity];
    u8* order[capacity];
    // The root is live at entry. A live parent's two current links must
    // match before touching ANY cached descendants. Never trust size alone.
    bool same(u8* head,u32 length) const {
        if(size!=length||sentinel!=head||get<u8*>(head,8)!=shape[0].node)return false;
        for(u32 i=0;i<size;i++){
            auto &s=shape[i];
            if(get<u8*>(s.node,0)!=s.left||get<u8*>(s.node,16)!=s.right)return false;
        }
        return true;
    }
    bool build(u8* head,u32 length){
        size=0;sentinel=head;
        u8 *node=get<u8*>(head,8),*parent=head;
        u32 sorted=0,seen=0,depth=0,stack[64];
        while(node!=head||depth){
            while(node!=head){
                if(!node||depth>=64||seen>=length||node[25]||get<u8*>(node,8)!=parent)return false;
                auto &s=shape[seen];s={node,get<u8*>(node,0),get<u8*>(node,16)};
                stack[depth++]=seen++;parent=node;node=s.left;
            }
            auto &s=shape[stack[--depth]];
            order[sorted++]=s.node;parent=s.node;node=s.right;
        }
        if(sorted!=length||order[0]!=get<u8*>(head,0)||order[length-1]!=get<u8*>(head,16))return false;
        size=length;
        return true;
    }
};
static Index lists[4];
static std::atomic_flag occupied=ATOMIC_FLAG_INIT;
struct Window {u8 *system,*scene;u32 step,depth;bool active,busy;};
static thread_local Window window{};
#include "team_probe090.h"
#include "scoring087.h"
#include "team_walk090.h"
static void begin(u8* scene){
    Pass(base+0xdac5b0)(scene);
    if(window.depth++)return;
    u8* sys=get<u8*>(base,ant::systemPtr);
    if(!sys||!scene||get<u8*>(sys,0x68)!=scene||occupied.test_and_set(std::memory_order_acquire))return;
    for(auto& c:lists)c.size=0;
    window={sys,scene,get<u32>(sys,0xce0),1,true,false};
    team90::declined91=0;
    if(score87::probe&&!score87::state.stamp)score87::state.stamp=GetTickCount64();
    if(aiwatch::enabled)aiwatch::observe();
    frame94::objectBoundary(true);
}
static void end(u8* scene){
    if(window.depth==1&&window.active)frame94::objectBoundary(false);
    if(window.depth==1)actorProbe::foot86::ai88::close();
    if(window.depth && --window.depth==0 && window.active){
        actorProbe::detail84::step();
        aim87::close(window.step);
        if(score87::probe)score87::closeStep(window.step);
        team90::declined91=0;
        window.active=false;
        motion92::poll();
        key93::poll();
        occupied.clear(std::memory_order_release);
    }
    Pass(base+0xdb04b0)(scene);
}
static std::atomic<bool> seenHit{},seenBuild{};
struct Lock {
    u8* slot=nullptr;
    explicit Lock(u8* address){
        reinterpret_cast<void(*)(u8**,u8*)>(base+0x50bc0)(&slot,address);
    }
    ~Lock(){reinterpret_cast<void(*)(u8**)>(base+0x50be0)(&slot);}
};
// Single teams retain the original index. A bounded group of independent
// rosters can instead use the optional, non-caching multi-team traversal.
template<bool Watch>
static score87::Result walk(u8* registry,int team,u8* task,u8* self,score87::Observation& q,ptr callback){
    namespace s=score87;
    u64 start=0,locked=0;
    if constexpr(Watch)if(q.timed)start=ant::clockTicks();
    Lock lock(registry+8);
    if constexpr(Watch)if(q.timed){locked=ant::clockTicks();q.lock=locked-start;}
    auto rows=get<u8*>(registry,0x38);
    u64 count=get<u64>(registry,0x48);
    if(!rows||count>64||unsigned(team)>=count)return s::invalid;
    auto origin=rows+56*team;
    auto relation=get<int*>(origin,0x18);
    if(!relation||get<u64>(origin,0x28)!=count)return s::invalid;
    u8* head=nullptr;
    unsigned side=0;u32 n=0;
    for(unsigned i=0;i<count;i++){
        if(relation[i]!=2)continue;
        auto row=rows+i*56;
        auto h=get<u8*>(row,0);
        if(!h||!h[25])return s::invalid;
        auto size=get<u64>(row,8);
        if(!size&&get<u8*>(h,0)==h)continue;
        if(head){
            if(team90::enabled)team90::run<Watch>(rows,relation,unsigned(count),team,head,n,side,i,task,self,callback,q);
            return s::multi;
        }
        if(size<minSize&&(!size||(!small89&&!team90::enabled)||!s::optimize))return s::small;
        if(size>capacity)return s::large;
        head=h;n=u32(size);side=i;
    }
    if(!head)return s::empty;
    if(n<minSize&&!small89)return s::small;
    // Preserve all single-team and structural checks for small trees.
    // The control arm explicitly releases the lock and calls the full
    // native finder, just like 0.8.8. It does not warm the order cache.
    if constexpr(Watch)if(n<minSize&&q.timed&&!(s::state.rng&32u)){
        q.size=n;q.controlTiny=true;
        return s::small;
    }
    auto& cache=lists[side%4];
    bool hit=cache.same(head,n);
    if(!hit&&!cache.build(head,n))return s::tree;
    q.size=n;
    // A different owner must see the complete unmodified walk.
    if(get<ptr>(base,bridge88::slot)!=callback)return s::changed;
    if(s::optimize){
        // Re-check after waiting for the lock, before any candidate side effect.
        if(!s::live(callback)||get<ptr>(task,0)!=base+0x17c2948||get<ptr>(task,0x28)!=self||
           get<ptr>(self,0x548)||get<int>(self,0x314)!=team)return s::changed;
        q.fast=(_mm_getcsr()&0x1f80)==0x1f80;
        if constexpr(Watch)if(q.timed&&!(s::state.rng&32u))q.fast=false;
    }
    if constexpr(Watch)if(q.timed&&n>=minSize){start=ant::clockTicks();q.index=start-locked;}
    const auto visit=Visit(callback);
    const bool partner=callback!=base+bridge88::stock;
    if constexpr(Watch)if(partner)++s::state.sum.cooperating;
    if(q.fast&&partner){
        // The reviewed callback delegates other objects to stock. Give
        // all helicopter candidates to their owner, including unmarked
        // models. Never repeat the visitor or replay prior effects.
        u32 routed=0,direct=0;
        for(u32 i=0;i<n;i++){
            auto obj=get<u8*>(cache.order[i],0x20);
            if(obj[0x2e8]||(obj[0x380]&0x80))continue;
            if(bridge88::heli(obj)||get<ptr>(self,0x548)){
                if constexpr(Watch)++routed;
                visit(task,obj);
            }else{
                if constexpr(Watch)++direct;
                s::consider(task,obj);
            }
        }
        if constexpr(Watch){s::state.sum.direct+=direct;s::state.sum.routed+=routed;}
    }else if(q.fast){
        for(u32 i=0;i<n;i++){
            auto obj=get<u8*>(cache.order[i],0x20);
            if(obj[0x2e8]||(obj[0x380]&0x80))continue;
            // Prefer the original visitor if a live preference appeared.
            // No re-walk or replay of callbacks after a prior write.
            if(get<ptr>(self,0x548))visit(task,obj);
            else s::consider(task,obj);
        }
    }else{
        for(u32 i=0;i<n;i++){
            auto obj=get<u8*>(cache.order[i],0x20);
            if(!obj[0x2e8]&&!(obj[0x380]&0x80))visit(task,obj);
        }
    }
    if constexpr(Watch)if(q.timed&&n>=minSize)q.visit=ant::clockTicks()-start;
    return hit?s::hit:s::built;
}
template<bool Watch>
static void search(u8* registry,int team,u8* task){
    namespace s=score87;
    auto native=Find(base+0x5e0f20);
    if(!window.active||window.depth!=1||window.busy){
        if constexpr(Watch)++s::state.sum.out;
        return native(registry,team,task);
    }
    s::Observation q;
    if constexpr(Watch){
        q.timed=ant::select(s::state.rng,31);
        if(q.timed)q.start=ant::clockTicks();
    }
    auto fail=[&](s::Result route){
        native(registry,team,task);
        if constexpr(Watch)s::record(route,q);
    };
    if(!registry||!task||unsigned(team)>=64||get<u8*>(base,ant::systemPtr)!=window.system||
       get<u8*>(window.system,0x68)!=window.scene||get<u32>(window.system,0xce0)!=window.step||
       registry!=get<u8*>(base,ant::table)||get<ptr>(task,0)!=base+0x17c2948)
        return fail(s::other);
    auto self=get<u8*>(task,0x28);
    if constexpr(Watch)q.kind=s::family(self);
    if(!self||get<ptr>(self,0x548)||get<int>(self,0x314)!=team)return fail(s::source);
    auto callback=get<ptr>(base,bridge88::slot);
    if(!bridge88::accept(callback,true)||(s::optimize&&!s::live(callback))){
        if constexpr(Watch)++s::state.sum.rejected;
        return fail(s::changed);
    }
    window.busy=true;
    struct Done {~Done(){window.busy=false;}} done;
    auto route=walk<Watch>(registry,team,task,self,q,callback);
    if(route==s::multi&&q.teams.route==team90::completed){
        if constexpr(Watch)s::record(route,q);
        return;
    }
    if(route!=s::built&&route!=s::hit)return fail(route);
    if constexpr(Watch)s::record(route,q);
    if(logging){
        bool hit=route==s::hit;
        auto &seen=hit?seenHit:seenBuild;
        if(!seen.load(std::memory_order_relaxed)&&!seen.exchange(true))
            logline(hit?"USED StepTargets reused nodes=":"USED StepTargets built nodes=",q.size,true);
    }
}
static void find(u8* registry,int team,u8* task){
    return score87::probe?search<true>(registry,team,task):search<false>(registry,team,task);
}
}
