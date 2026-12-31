#pragma once
// A scoped observer for this one synchronous GiantAnt box query. The
// original receiver stays intact. Forward whole groups if any part is
// uncertain. No changes to shared world methods or object vtables.
namespace gather {
constexpr u32 site=0x6ca485;
using Box=void(*)(u8*,u8*,u8*,u8*,u8*);
using Emit=void(*)(u8*,u32);
constexpr ant::Range signatures[]={
    {0x6c911f,66,0x20785a58},{0x109da0,610,0x4ce67c75},
    {0x11a9ec0,112,0x889f9aa4},{0x11a70b0,976,0x721815e5},
    {0x11aa760,60,0xc310b059},{0xe4d260,276,0xa74396a9}
};
static bool valid(){
    for(auto s:signatures)if(!crowd::sig(s.r,s.n,s.h))return false;
    return get<ptr>(base,0x1768f40)==base+0x109da0 &&
           get<ptr>(base,0x18bc9c0+0x1b8)==base+0xe4d260;
}
struct Relay {
    alignas(16) u8 receiver[0x90];
    u8 *real,*world,*self;
    int team;
    ant::batch::View view;
    ant::batch::Column groups;
    ant::Probe inspect;
    u32 probe,omitted,blocks,miss;
    bool shared;
};
static bool reuse=false;
static std::atomic<bool> off{},reported{},reportedReuse{};
static int prepare(void* data){
    auto &r=*static_cast<Relay*>(data);
    auto c=r.real;
    if(get<ptr>(c,0)!=base+0x1768f40||get<ptr>(c,8)||c[40]||c[41]!=1||c[56]||get<ptr>(c,128))
        return 0;
    auto self=r.self=get<u8*>(c,0x168-0xb0);
    if(uintptr_t(self)+0x1950!=uintptr_t(c)||!ant::liveAnt(self))return 0;
    if(get<ptr>(c,48)!=nullptr&&get<ptr>(c,48)!=self)return 0;
    r.team=get<int>(self,0x314);
    if(!ant::rejects(r.team)||!r.view.open(r.world))return 0;
    return r.groups.open(get<u8*>(r.world,0x58)+0xd8,1)?1:0;
}
template<bool Reuse> static int group(void* data){
    auto &r=*static_cast<Relay*>(data);
    auto id=r.probe;
    if(get<int>(r.self,0x314)!=r.team||!ant::rejects(r.team))return 0;
    // The collector expands property 1 into active child shapes. Validate
    // the same handle and the same world before following that list.
    auto i=id&0xffffff;
    if(i>=r.view.count || i==0xffffff)return 0;
    auto body=r.view.bodies+size_t(i)*176;
    if(!(body[84]&3)||get<u32>(body,80)!=id)return 0;
    auto h=r.view.handles.readAt(i);
    if(!ant::aligned(h)||get<u8*>(h,0x100)!=r.world||get<u32>(h,0xf0)!=id)return 0;
    if(get<ptr>(r.real,48)==r.self&&r.view.owners.readAt(i)==r.self)return 0;
    auto g=r.groups.readAt(i);
    if(!ant::aligned(g))return 0;
    auto head=get<u8*>(g,160);
    if(!ant::aligned(head))return 0;
    auto node=get<u8*>(head,0);
    int n=0;
    // This synchronous read-only walk makes no game calls. An owner
    // observation expires at the end of its contiguous run of active
    // parts, even if the next group happens to be the same group.
    u8* prior=nullptr;
    bool repeated=false,shared=false;
    for(unsigned j=0;node!=head;j++,node=get<u8*>(node,0)){
        if(j>=1024||!ant::aligned(node))return 0;
        if(!node[160])continue;
        auto handle=get<u8*>(node,16);
        if(!ant::aligned(handle))return 0;
        auto actor=r.view.resolve(r.world,get<u32>(handle,0xf0));
        if constexpr(Reuse){
            // resolve still checked the full ID, flags, world, current
            // handle and owner column for this individual part.
            if(!actor)return 0;
            if(actor==prior){
                repeated=true;
            }else{
                if(repeated&&(!ant::liveAnt(prior)||get<int>(prior,0x314)!=r.team))return 0;
                shared|=repeated;
                if(!ant::liveAnt(actor)||get<int>(actor,0x314)!=r.team)return 0;
                prior=actor;repeated=false;
            }
        }else if(!ant::liveAnt(actor)||get<int>(actor,0x314)!=r.team)return 0;
        ++n;
    }
    if constexpr(Reuse){
        if(repeated&&(!ant::liveAnt(prior)||get<int>(prior,0x314)!=r.team))return 0;
        if(shared||repeated)r.shared=true;
    }
    return n;
}
static void emit(Relay* r,u32 id){
    auto forward=Emit(base+0x109da0);
    if(r->miss<4 && !off.load(std::memory_order_relaxed)){
        r->probe=id;
        auto n=ant::checked(nullptr,r->inspect,r);
        if(n>0){
            r->omitted+=n;++r->blocks;r->miss=0;
            // Avoid maintaining a run for scattered owners. This decision
            // expires at the end of the current native box query.
            if(r->blocks==2&&!r->shared)r->inspect=group<false>;
            return;
        }
        ++r->miss;
        if(n<0&&!off.exchange(true))logline("AntGather OFF group read failed");
    }
    forward(r->real,id);
}
static void box(u8* out,u8* world,u8* a,u8* b,u8* radius){
    auto native=Box(base+0x11a70b0);
    auto s=ant::local.active;
    if(!s||s->busy||s->controller+0xb0!=out||s->origin!=a||a!=b||
       uintptr_t(world)!=get<uintptr_t>(base,ant::systemPtr)+16||
       ant::stopped.load(std::memory_order_relaxed)||ant::batch::fallback.load(std::memory_order_relaxed)||
       off.load(std::memory_order_relaxed))
        return native(out,world,a,b,radius);
    if(ant::comparePipeline && ant::select(ant::local.nextPipeline,31)){
        s->baseline=(ant::local.nextPipeline&32)==0;
        s->start=ant::clockTicks();
        if(s->baseline)return native(out,world,a,b,radius);
    }
    Relay r{};r.real=out;r.world=world;
    r.inspect=reuse?group<true>:group<false>;
    auto ready=ant::checked(nullptr,prepare,&r);
    if(ready<=0){
        if(ready<0&&!off.exchange(true))logline("AntGather OFF receiver read failed");
        return native(out,world,a,b,radius);
    }
    s->busy=true;
    struct Clear{ant::Scope* s;u8* real;~Clear(){s->busy=false;memset(real+8,0,8);}} clear{s,out};
    // 11A70B0 initializes receiver +8 and +20 and copies +10 into the
    // native query. Its synchronous collector calls only the first slot.
    static const ptr methods[]={(ptr)emit};
    const auto table=methods;
    memcpy(r.receiver,&table,8);memcpy(r.receiver+16,out+16,4);
    memcpy(out+8,&world,8);memset(out+32,0,4);
    // Each sampled request is processed exactly once. Both arms keep the
    // same group collection and differ only in owner validation.
    const bool timed=ant::ownerSample&&ant::select(ant::local.nextOwner,63);
    const int arm=timed?int((ant::local.nextOwner>>6)&1):1;
    if(!arm)r.inspect=group<false>;
    const u64 before=timed?ant::clockTicks():0;
    native(r.receiver,world,a,b,radius);
    if(timed){
        auto total=u64(get<u32>(out,32))+r.omitted;
        ant::record(ant::local.meter.ownerCost[total>=256][arm],before,total);
    }
    s->omitted=r.omitted;
    if(logging){
        auto &m=ant::local.meter;
        ++m.gatherCalls;m.groups+=r.blocks;m.early+=r.omitted;
        if(r.omitted&&!reported.load(std::memory_order_relaxed)&&!reported.exchange(true))
            logline("USED AntGather skipped parts=",r.omitted,true);
        if(r.shared&&!reportedReuse.load(std::memory_order_relaxed)&&!reportedReuse.exchange(true))
            logline("USED AntGroupReuse same owner in one active group");
    }
}
}
