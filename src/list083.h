#pragma once
// Included inside pieceBatch. One render list, one mode calculation. The
// mutable list, layout, geometry, program, pass count and context live in the
// game. Keep all native uploads, state changes and DrawIndexed calls in order.
namespace pass83 {
using Setup=void(*)(u8*,u32);
using Bind=void(*)(u8*,u32,u32,ptr*);
using Layout=void(*)(u8*,ptr);
using Vertex=void(*)(u8*,u32,ptr);
using Index=void(*)(u8*,ptr);
using State=void(*)(u8*,ptr,u64,u64);
using Flush=void(*)(u8*,ptr);
using Issue=void(*)(u8*,u32,u32,int);
#include "draw_bridge085.h"
static bool enabled=false,geometry=false;
static bool valid(){
    return piece082::uploadsOK()&&(piece082::meterOK()||bridge85::verifiedBody())&&
        crowd::sig(0x1103da0,306,0x70ea4927)&&
        match(piece082::transpose,piece082::code,sizeof piece082::code)&&
        crowd::sig(0x1103f1c,254,0xf1546586)&&
        crowd::sig(0x10ffac0,299,0xf6f04832)&&crowd::sig(0x1110490,47,0xfb02a7a0)&&
        crowd::sig(0x113e840,170,0xcb5f083f)&&crowd::sig(0x113e680,135,0x8221b62a);
}
// The native piece has two indexed draw dispatches (adjacent material
// reuse and the pass loop). A later-loaded first-person filter can own
// either interior site while leaving all checked entry points untouched.
// Inspect both complete six-byte sites at each list boundary, before setup.
// get<> uses memcpy, including for the unaligned second site.
static inline bool drawSitesOK(){
    constexpr auto unchanged=[](u32 off){
        return get<u32>(base,off)==0xff018b48u && get<u16>(base,off+4)==0x6050u;
    };
    return unchanged(0x10ff556)&&unchanged(0x10ff5c1);
}
static __attribute__((noinline,cold)) bool yieldToFilter(){
    static std::atomic<bool> reported{false};
    if(logging&&!reported.load(std::memory_order_relaxed)&&!reported.exchange(true,std::memory_order_relaxed)){
        const auto err=GetLastError();
        const unsigned csr=_mm_getcsr();
        logline("NATIVE PiecePassBatch draw filter");
        _mm_setcsr(csr);SetLastError(err);
    }
    return false;
}
template<bool Count=false>static inline bool allowDraw(){
    if(drawSitesOK())return true;
    if(!bridge85::approved()){
        if constexpr(Count)++bridge85::local.unknown;
        return yieldToFilter();
    }
    auto& t=bridge85::local;
    if(*t.guard!=0){
        if constexpr(Count)++t.protectedLists;
        return false;
    }
    if constexpr(Count)++t.fast;
    return true;
}
template<bool Count=false>static inline bool eligible(u32 mode){
    // Also yield to later redirects at entries that the combined path
    // would otherwise bypass. Resolve before the first side effect.
    return mode<=4&&get<u32>(base,0x1103da0)==0x244c894c&&get<u32>(base,0x10ff4e0)==0x41555340&&
        get<u32>(base,0x10ffac0)==0x245c8948&&get<u32>(base,0x1110490)==0x2874c985&&
        get<u32>(base,0x1103fd1)==0xffb50ae8&&get<u32>(base,0x10ff4f7)==0x0005c4e8&&
        get<u32>(base,0x1103f78)==0x03b8e3e8&&
        (!geometry||(get<u32>(base,0x113e840)==0x83485340u&&get<u32>(base,0x113e680)==0x74d28548u))&&
        allowDraw<Count>();
}
struct Detail {
    u64 lists,items,hidden,rigid,bound,choices,denied,states,flushes,draws;
    u64 initTicks,bindTicks,selectTicks,stateTicks,drawTicks;
    u64 adjacent,multi,applyTicks;
};
struct Compare { u64 n,ticks; };
struct Sample { Compare arm[2];Detail stage; };
struct Stats { Sample bins[2][5]; };
static thread_local Stats extra{};
static void report(ProbeLog& log,Stats& s,u64 up,u64 hz){
    char buf[640];
    for(unsigned route=0;route<2;route++)for(unsigned m=0;m<5;m++){
        auto& b=s.bins[route][m];auto& d=b.stage;
        if(!b.arm[0].n&&!b.arm[1].n&&!d.lists)continue;
        snprintf(buf,sizeof buf,"LIST_PASS tid=%lu up=%llu hz=%llu route=%u mode=%u old=%llu old_ticks=%llu batch=%llu batch_ticks=%llu lists=%llu parts=%llu hidden=%llu rigid=%llu binds=%llu selections=%llu refused=%llu states=%llu flushes=%llu draws=%llu setup_ticks=%llu bind_ticks=%llu select_ticks=%llu state_ticks=%llu draw_ticks=%llu",
            GetCurrentThreadId(),up,hz,route,m,b.arm[0].n,b.arm[0].ticks,b.arm[1].n,b.arm[1].ticks,
            d.lists,d.items,d.hidden,d.rigid,d.bound,d.choices,d.denied,d.states,d.flushes,d.draws,
            d.initTicks,d.bindTicks,d.selectTicks,d.stateTicks,d.drawTicks);
        log.line(buf);b={};
    }
}
static inline ptr resource(u8* obj,u32 slot){
    const auto ref=get<u8*>(obj,slot);
    return ref?get<ptr>(ref,0):nullptr;
}
template<class T> static inline T method(u8* self,u32 off){
    return get<T>(get<u8*>(self,0),off);
}
template<bool Timed>static inline void bind(u8* ctx,ptr value,Detail* d){
    if(get<ptr>(ctx,0xcd0)==value)return;
    auto dev=get<u8*>(ctx,8);memcpy(ctx+0xcd0,&value,8);
    method<Bind>(dev,0x38)(dev,1,1,&value);
    if constexpr(Timed)++d->bound;
}
#include "material091.h"
struct Previous {ptr material;u64 key;};
struct Plan {u32 mode,program,layout;bool force;};
static inline Plan plan(u32 mode,u8 flag){
    auto k=flag?2u:mode<3?mode:0u;
    return {mode,32u+16u*k,80u+48u*k,flag!=0};
}
static inline void bindGeometry(u8* ctx,u8* source){
    // Verify the complete resource tuple against live state. Slot 0 only.
    auto vb=get<u8*>(source,32);
    ptr buf=vb?get<ptr>(vb,0):nullptr;
    u32 stride=vb?get<u32>(vb,36):0;
    if(get<ptr>(ctx,0x400)!=buf||get<u32>(ctx,0x500)!=stride||get<u32>(ctx,0x580)){
        u32 start=0;
        memcpy(ctx+0x400,&buf,8);memcpy(ctx+0x500,&stride,4);memcpy(ctx+0x580,&start,4);
        auto dev=get<u8*>(ctx,8);
        method<void(*)(u8*,u32,u32,ptr*,u32*,u32*)>(dev,0x90)(dev,0,1,&buf,&stride,&start);
    }
    // The vertex callback can change the index descriptor and device.
    auto ib=get<u8*>(source,72);
    ptr index=ib?get<ptr>(ib,0):nullptr;
    u32 format=ib?get<u32>(ib,36):57;
    if(get<ptr>(ctx,0x3f0)!=index||get<u32>(ctx,0x3f8)!=format||get<u32>(ctx,0x3fc)){
        u64 info=format;
        memcpy(ctx+0x3f0,&index,8);memcpy(ctx+0x3f8,&info,8);
        auto dev=get<u8*>(ctx,8);
        method<void(*)(u8*,ptr,u32,u32)>(dev,0x98)(dev,index,format,0);
    }
}
static inline u64 select(u8* mesh,u8* ctx,const Plan& p){
    auto desc=get<u8*>(mesh,0);
    if(p.mode==3&&!(get<u8*>(desc,0x68)[0x21]&1))return ~u64(0);
    const auto key=get<u64>(desc,p.program);
    if(p.force&&key==~u64(0))return key;
    auto layout=resource(get<u8*>(desc,0x58),p.layout);
    if(get<ptr>(ctx,0x9c0)!=layout){
        auto dev=get<u8*>(ctx,8);memcpy(ctx+0x9c0,&layout,8);
        method<Layout>(dev,0x88)(dev,layout);
    }
    // Re-read the source after Layout. The original pair shares that source.
    auto source=get<u8*>(get<u8*>(mesh,0),0x58);
    if(geometry)bindGeometry(ctx,source);
    else {
        Vertex(base+0x113e840)(ctx,0,get<ptr>(source,32));
        Index(base+0x113e680)(ctx,get<ptr>(source,72));
    }
    u32 topo=get<u32>(get<u8*>(mesh,0),96);
    if(topo!=get<u32>(ctx,0x1f8)){
        auto flags=get<u32>(ctx,120)|8u;
        memcpy(ctx+120,&flags,4);memcpy(ctx+0x1f8,&topo,4);
    }
    return key;
}
template<bool Timed>
static inline void issue(u8* ctx,u32 elements,Detail* d){
    u64 stamp=0;
    if constexpr(Timed)stamp=palette081::clock();
    if(get<u32>(ctx,120)){
        Flush(base+0x11597e0)(ctx+32,get<ptr>(ctx,8));
        if constexpr(Timed)++d->flushes;
    }
    if constexpr(Timed){auto next=palette081::clock();d->stateTicks+=next-stamp;stamp=next;}
    auto dev=get<u8*>(ctx,8);
    method<Issue>(dev,0x60)(dev,elements,0,0);
    if constexpr(Timed){d->drawTicks+=palette081::clock()-stamp;++d->draws;}
}
template<bool Timed>
static inline void emit(u8* ctx,u8* mesh,const Plan& p,Previous& prev,Detail* d){
    u64 t=0;
    if constexpr(Timed)t=palette081::clock();
    auto key=select(mesh,ctx,p);
    if constexpr(Timed){
        d->selectTicks+=palette081::clock()-t;++d->choices;d->denied+=key==~u64(0);
    }
    if(key==~u64(0))return;
    auto mat=get<u8*>(mesh,8);
    auto elements=get<u32>(get<u8*>(mesh,0),24);
    // Only the native single-pass adjacency rule. Do not persist it on a
    // later list, reuse a palette or omit a device draw.
    if(prev.material==mat&&prev.key==key){
        if constexpr(Timed)++d->adjacent;
        return issue<Timed>(ctx,elements,d);
    }
    auto prog=get<u8*>(get<u8*>(get<u8*>(mat,0),0),0x58);
    const auto passes=get<u64>(prog+32*key,24);
    if constexpr(Timed)d->multi+=passes>1;
    for(u64 i=0;i<passes;++i){
        unsigned bucket=6;
        auto instance=get<u8*>(mat,0);
        if constexpr(Timed){
            if(material91::current)bucket=material91::bin(instance,key,i);
            t=palette081::clock();
        }
        State(base+0x1151330)(ctx,instance,key,i);
        if constexpr(Timed){++d->states;auto dt=palette081::clock()-t;d->stateTicks+=dt;d->applyTicks+=dt;
            if(auto stats=material91::current){++stats->count[bucket];stats->time[bucket]+=dt;}
        }
        issue<Timed>(ctx,elements,d);
    }
    prev=passes==1?Previous{mat,key}:Previous{nullptr,~u64(0)};
}
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
template<bool Timed>
static __attribute__((noinline)) void execute(u8* object,u8* ctx,u32 mode,u8* sk,u8* poses,u8 flag,Detail* d){
    if constexpr(Timed)++d->lists;
    if(mode==3&&!object[96])return;
    u64 t=0;
    if constexpr(Timed)t=palette081::clock();
    Setup(base+0x10ff300)(ctx,mode);
    if constexpr(Timed)d->initTicks+=palette081::clock()-t;
    const Plan p=plan(mode,flag);
    const auto offset=mode==2?0xd0u:0xb0u;
    Previous prev{nullptr,~u64(0)};
    for(u64 i=0;i<get<u64>(object,offset+16);++i){
        // Count and list can change in the previous draw.
        const auto it=get<u8*>(get<u8*>(object,offset)+8*i,0);
        auto meta=get<u8*>(it,0);
        auto mesh=get<u8*>(it,8);
        if constexpr(Timed)++d->items;
        if(meta[0]==1){
            if constexpr(Timed)++d->hidden;
            continue;
        }
        if constexpr(Timed)t=palette081::clock();
        if(get<signed char>(get<u8*>(mesh,0),8)>0){
            bind<Timed>(ctx,resource(sk,104),d);
        }else{
            auto host=get<u8*>(object,112);
            const auto row=get<int>(get<u8*>(meta,40),8);
            auto src=(const float*)(get<u8*>(poses,8)+i64(row)*64);
            __m128 a=_mm_loadu_ps(src),b=_mm_loadu_ps(src+4),c=_mm_loadu_ps(src+8),e=_mm_loadu_ps(src+12);
            _MM_TRANSPOSE4_PS(a,b,c,e);
            alignas(16) float x[16];
            _mm_store_ps(x,a);_mm_store_ps(x+4,b);_mm_store_ps(x+8,c);_mm_store_ps(x+12,e);
            Upload(base+0x113f860)(host+0x548,ctx,x);
            bind<Timed>(ctx,resource(host,0x568),d);
            if constexpr(Timed)++d->rigid;
        }
        if constexpr(Timed)d->bindTicks+=palette081::clock()-t;
        emit<Timed>(ctx,mesh,p,prev,d);
    }
}
#pragma GCC pop_options
static void run(ptr a,ptr b,u32 mode,ptr sk,ptr poses,u8 flag){
    if(!eligible(mode))return List(base+0x1103da0)(a,b,mode,sk,poses,flag);
    execute<false>((u8*)a,(u8*)b,mode,(u8*)sk,(u8*)poses,flag,nullptr);
}
}
