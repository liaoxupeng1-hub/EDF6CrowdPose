#pragma once
// Included in actorProbe. Fixed, per-thread storage. No dereference of
// another entity or extension of a native reference's lifetime.
namespace detail84 {
static bool enabled=false;
enum Phase84 { first, second, head, scan, count84 };
using StageFn=void(*)(u8*,u8*,u8*);
struct Part {u64 n,ticks,pose,proxy;};
struct Leaf {u32 table;u64 n,ticks;};
struct Meter {
    Part part[count84];
    u64 sampled,roots,mode2,subtick,parts,headRows,history,one,two,more;
    u64 called,unscoped,steps,total,peak,hist[7];
    Leaf other[128],effects[2]; u64 unmapped,extra;
};
static thread_local Meter m{};
static thread_local u64 perStep{};
static thread_local uintptr_t owner{};
static void step(){
    auto n=perStep;perStep=0;
    if(!enabled)return;
    ++m.steps;m.total+=n;if(n>m.peak)m.peak=n;
    ++m.hist[n==0?0:n==1?1:n<4?2:n<8?3:n<16?4:n<32?5:6];
}
static inline void sample(Group& g,u8* vt,u64 elapsed){
    if(&g==&local.bin[1][Humanoid]){++m.sampled;m.roots+=elapsed;return;}
    if(&g!=&local.bin[1][Other])return;
    auto d=uintptr_t(vt)-uintptr_t(base);
    if(!d||d>UINT32_MAX||!imageRange(u32(d),48)){++m.unmapped;m.extra+=elapsed;return;}
    // EfsBullet and EfsBullet_HitAreaEffect can outlive the shooter.
    // Keep each family separate even when it misses the top six. These
    // are class-wide timings, not resource, shooter or visibility tags.
    if(d==0x179e368||d==0x179ec28){
        auto& x=m.effects[d==0x179ec28];x.table=u32(d);++x.n;x.ticks+=elapsed;return;
    }
    unsigned slot=(u32(d)>>3)*2654435761u>>25;
    for(int i=0;i<128;i++){
        auto& x=m.other[(slot+i)&127];
        if(!x.table||x.table==d){x.table=u32(d);++x.n;x.ticks+=elapsed;return;}
    }
    ++m.unmapped;m.extra+=elapsed;
}
static inline Ticket* matchRoot(u8* data,unsigned off,int parent){
    auto t=active();
    if(!enabled||!t||!t->slot||t->inActor||t->g!=&local.bin[1][Humanoid]||
       t->level!=parent||t->controller!=uintptr_t(data)+(0xe00-off))return nullptr;
    return t;
}
template<int I,class F>static inline void timed(Ticket& t,F fn){
    auto& p=m.part[I];auto* c=t.g->part;
    auto a=c[pose].ticks,b=c[proxyBody].ticks;
    struct Resume {Ticket& t;int prior;~Resume(){t.level=prior;}} saved{t,t.level};
    t.level=I+1;auto start=ant::clockTicks();fn();auto elapsed=ant::clockTicks()-start;
    ++p.n;p.ticks+=elapsed;p.pose+=c[pose].ticks-a;p.proxy+=c[proxyBody].ticks-b;
}
template<int I>static void stage(u8* group,u8* tick,u8* mat){
    auto native=StageFn(base+(I==first?0x4994d0:0x496b30));
    auto* t=matchRoot(group,0x6c0,0);
    if(!t)return native(group,tick,mat);
    if constexpr(I==second){
        m.mode2+=get<int>(group,0x30c)==2;
        m.subtick+=tick&&get<int>(tick,4)!=0;
        m.parts+=get<u64>(group,0x18);
    }
    timed<I>(*t,[&]{native(group,tick,mat);});
}
#include "head085.h"
static void controlHead(u8* self,u8* tick){
    auto native=Action(base+0x483aa0);
    auto t=matchRoot(self,0x760,second+1);if(!t)return native(self,tick);
    auto n=get<u64>(self,0x78);m.headRows+=n;m.history+=get<u64>(self,0x1a0);
    m.one+=n==1;m.two+=n==2;m.more+=n>2;
    if(head85::enabled)return head85::sample(*t,native,self,tick,n);
    timed<head>(*t,[&]{native(self,tick);});
}
static void pick(u8* self){
    auto native=Sync(base+0x484310);
    if(enabled&&local.depth==1&&owner&&uintptr_t(self)==owner+0x760){
        ++m.called;
        if(targets::window.active&&targets::window.depth==1)++perStep;
        else ++m.unscoped;
    }
    auto t=matchRoot(self,0x760,0);if(!t)return native(self);
    timed<scan>(*t,[&]{native(self);});
}
// Only untouched code slices. The preexisting pose and proxy call edits lie
// outside them. A conflict in any one of the four optional sites declines all.
static bool valid(){
    return crowd::sig(0x472a93,62,0xecd477e9)&&crowd::sig(0x472b80,32,0x19f88953)&&
           crowd::sig(0x496b30,66,0x6cc43a64)&&crowd::sig(0x483aa0,102,0x2276be75)&&
           crowd::sig(0x484310,66,0x64ffddf4)&&crowd::sig(0x4994d0,84,0x6f325176);
}
static bool install(){
    if(!valid())return false;
    Edit sites[]={{0x472aaa,5,(ptr)stage<first>},{0x472ac1,5,(ptr)stage<second>},
                  {0x496b61,5,(ptr)controlHead},{0x472b94,5,(ptr)pick}};
    return enabled=commitEdits(sites,4,valid);
}
static void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    if(!enabled)return;
    head85::output(log,up,span,hz);
    char text[830];const auto tid=GetCurrentThreadId();
    if(m.sampled||m.steps||m.called){
        snprintf(text,sizeof text,"HUMAN_ROOT tid=%lu up=%llu span=%llu hz=%llu n=%llu ticks=%llu mode2=%llu subtick=%llu parts=%llu rows=%llu history=%llu one=%llu two=%llu many=%llu called=%llu unscoped=%llu steps=%llu total=%llu peak=%llu h0=%llu h1=%llu h2=%llu h4=%llu h8=%llu h16=%llu h32=%llu",
            tid,up,span,hz,m.sampled,m.roots,m.mode2,m.subtick,m.parts,m.headRows,m.history,m.one,m.two,m.more,
            m.called,m.unscoped,m.steps,m.total,m.peak,m.hist[0],m.hist[1],m.hist[2],m.hist[3],m.hist[4],m.hist[5],m.hist[6]);
        log.line(text);
        for(unsigned i=0;i<count84;++i){
            auto& x=m.part[i];
            snprintf(text,sizeof text,"HUMAN_PART tid=%lu up=%llu part=%u n=%llu ticks=%llu pose=%llu proxy=%llu",
                tid,up,i,x.n,x.ticks,x.pose,x.proxy);log.line(text);
        }
    }
    // Top six by sampled cost only. Put omitted and unknown records in
    // table=0 so the sampled root population is conserved exactly.
    for(auto& x:m.effects)if(x.n){
        snprintf(text,sizeof text,"OTHER_ROOT tid=%lu up=%llu span=%llu hz=%llu table=%lu n=%llu ticks=%llu",
                 tid,up,span,hz,x.table,x.n,x.ticks);log.line(text);
    }
    for(int i=0;i<6;i++){
        Leaf* best=nullptr;
        for(auto& v:m.other)if(v.n&&(!best||v.ticks>best->ticks))best=&v;
        if(!best)break;
        snprintf(text,sizeof text,"OTHER_ROOT tid=%lu up=%llu span=%llu hz=%llu table=%lu n=%llu ticks=%llu",
                 tid,up,span,hz,best->table,best->n,best->ticks);log.line(text);*best={};
    }
    for(auto& x:m.other){m.unmapped+=x.n;m.extra+=x.ticks;}
    if(m.unmapped){
        snprintf(text,sizeof text,"OTHER_ROOT tid=%lu up=%llu span=%llu hz=%llu table=0 n=%llu ticks=%llu",
                 tid,up,span,hz,m.unmapped,m.extra);log.line(text);
    }
    m={};
}
}
