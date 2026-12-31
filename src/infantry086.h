#pragma once
// Inside actorProbe. One SoldierBase shared call AFTER its events and pose
// update. Control flags are exclusions, never a statement of team identity.
// Even for an accepted AI pattern the numerical operation is side-neutral.
namespace foot86 {
constexpr u32 site=0x57584e,original=0x6ed800;
static bool optimize=false,observe=false;
struct Bin {
    u64 roots,ticks,peak,calls,parts,proxyTicks;
    u64 old,oldTicks,oldParts,trial,trialTicks,trialParts;
    u64 ok,used,shape,mixed,layout,numeric,foreign;
};
struct Stats {Bin bins[2][9];u32 seed;};
static thread_local Stats stats{};
static inline int identity(u8* actor){
    auto type=get<uintptr_t>(actor,0)-uintptr_t(base);
    int i=type==0x17cdf28?0:type==0x17d0ff8?1:type==0x17cf5b8?2:-1;
    if(i<0)return -1;
    const bool slot=get<int>(actor,0x338)!=-1;
    const bool input=get<ptr>(actor,0x340)!=nullptr;
    const unsigned role=actor[0x128]&3u;
    if(slot||input||role==2)return i+3;
    return role==1&&(actor[0x19]&actor[0x1a]&8)?i:i+6;
}
static inline void root(int stage,int code,u64 dt){
    auto& s=stats.bins[stage][code];++s.roots;s.ticks+=dt;s.peak=std::max(dt,s.peak);
}
static bool valid(){
    // No changes at the shared function, pre-pose call or internal world
    // submission. The existing ProxyBox owns one call within 109B80.
    return crowd::sig(0x575806,93,0x73dd1564)&&crowd::sig(original,1170,0x5baf1021)&&
        crowd::sig(0x511c0,758,0xfd55aae2)&&crowd::sig(0x109b50,42,0x2e78e3b8)&&
        crowd::sig(0xdac5b0,3,0x9b77e60d)&&crowd::sig(0xdb04b0,3,0x9b77e60d)&&
        get<u64>(base,0x109b80)==0x74894810245c8948ULL;
}
static inline bool currentSites(){
    return get<u64>(base,original)==0x74894810245c8948ULL&&
        get<u64>(base,0x109b80)==0x74894810245c8948ULL&&
        get<u64>(base,0x109b50)==0x6042290f00280f41ULL&&
        get<u64>(base,0x511c0)==0xd0ec814853c48b48ULL&&
        get<u64>(base,0x6edbf4)==0x938b48ff9635c7e8ULL&&
        get<u64>(base,0x6edc0c)==0xc38148ffa1bf3fe8ULL&&
        get<u64>(base,0x6edc53)==0x8e8b48ffa1bf28e8ULL&&
        get<u16>(base,0xdac5b0)==0xc2&&!base[0xdac5b2]&&
        get<u16>(base,0xdb04b0)==0xc2&&!base[0xdb04b2];
}
enum class Result{ok,shape,mixed,layout,numeric,foreign};
using Put=void(*)(u8*,u8*,const float*);
static bool range(uintptr_t p,size_t n){
    return p>=65536u&&p<=0x7fffffff0000ULL-n;
}
static bool finite64(const float* a){
    for(int j=0;j<16;j+=4){
        auto x=_mm_loadu_si128((const __m128i*)(a+j));
        auto exp=_mm_set1_epi32(0x7f800000);
        if(_mm_movemask_epi8(_mm_cmpeq_epi32(_mm_and_si128(x,exp),exp)))return false;
    }
    return true;
}
#include "matrix_gap089.h"
static Result plan(u8* c,proxy::Batch<32>& work,int& used,gap89::Gap& gap){
    const auto n=get<u64>(c,0x88);
    if(n<4||n>32)return Result::shape;
    const auto a=get<u8*>(c,0x78);
    if(!range(uintptr_t(a),n*192))return Result::layout;
    uintptr_t lo=UINTPTR_MAX,hi=0;used=0;
    for(unsigned j=0;j<n;++j){
        const auto p=a+j*192;
        if(!p[0xa4])continue;
        if(get<int>(p,0x9c)!=1)return Result::mixed;
        auto d=get<uintptr_t>(p,0xb0);
        if(!range(d,160)||(d&15))return Result::layout;
        lo=std::min(lo,d+96);hi=std::max(hi,d+160);
        work.nodes[used]=reinterpret_cast<u8*>(d);
        work.inputs[used++]={reinterpret_cast<float*>(get<u8*>(p,8)),nullptr};
    }
    auto clear=[&](uintptr_t p,size_t n){return range(p,n)&&(p>=hi||p+n<=lo||gap.accept(p,p+n,work.nodes,used));};
    if(used<4)return Result::shape;
    if(!clear(uintptr_t(a),n*192)||!clear(uintptr_t(c),512))return Result::layout;
    for(int j=0;j<used;++j){
        auto& item=work.inputs[j];
        const auto b=reinterpret_cast<const u8*>(item.local);
        if(!clear(uintptr_t(b),72))return Result::layout;
        auto link=get<u8*>(b,64);
        if(!clear(uintptr_t(link),8))return Result::layout;
        auto bone=get<u8*>(link,0);
        if(!clear(uintptr_t(bone),240))return Result::layout;
        item.world=reinterpret_cast<float*>(bone+176);
        if(!finite64(item.local)||!finite64(item.world))return Result::numeric;
    }
    return Result::ok;
}
// The two access markers are verified no-ops on this build. Retain their
// order around the original per-node writes and the whole native finish.
static __attribute__((noinline)) Result attempt(u8* c,int& used,gap89::Gap& gap){
    if(!currentSites())return Result::foreign;
    unsigned csr=_mm_getcsr();
    if((csr&0x1f80)!=0x1f80)return Result::numeric;
    proxy::Batch<32> work;
    auto state=plan(c,work,used,gap);
    if(state!=Result::ok)return state;
    // Use the four-wide local kernel. No worker, cached input, write or log
    // in the speculative part. Restore status on any degenerate basis.
    auto scene=get<u8*>(c,0xc0);
    if(!scene)return Result::layout;
    if(!proxy::compute(work.inputs,work.results,used)){
        _mm_setcsr(csr);return Result::numeric;
    }
    for(int j=0;j<used;++j)if(!finite64(work.results[j].v)){
        _mm_setcsr(csr);return Result::numeric;
    }
    if(!currentSites()){_mm_setcsr(csr);return Result::foreign;}
    auto group=c+0x110;
    Sync(base+0xdac5b0)(get<u8*>(scene,0x58));
    for(int j=0;j<used;++j)Put(base+0x109b50)(group,work.nodes[j],work.results[j].v);
    Sync(base+0x109b80)(group);
    Sync(base+0xdb04b0)(get<u8*>(get<u8*>(c,0xc0),0x58));
    return Result::ok;
}
#include "infantry088.h"
static void update(u8* c){
    auto native=Sync(base+original);
    auto t=observe?active():nullptr;
    if(!t||!t->slot||t->inActor||t->foot<0||uintptr_t(c)+0x70!=t->controller){
        gap89::Gap gap{};int used=0;
        if(optimize){
            const int code=identity(c-0xd90);
            if(code>=0&&code<3&&attempt(c,used,gap)==Result::ok)return;
            if(code>=6&&ai88::enabled&&(!t||!t->inActor)&&
               ai88::decision(c-0xd90,code-6,ai88::flags(c-0xd90))<=ai88::second&&
               attempt(c,used,gap)==Result::ok)return;
        }
        return native(c);
    }
    auto& b=stats.bins[1][t->foot];
    const auto n=get<u64>(c,0x88);
    auto& random=stats.seed;
    if(!random)random=0xea47bc3du;
    random^=random<<13;random^=random>>17;random^=random<<5;
    struct Resume {Ticket& t;~Resume(){t.inActor=false;}} saved{*t};
    t->inActor=true;
    // Time the real call once. Old includes the native endpoint. Trial also
    // includes admission cost, computations, writes and any fallback.
    gap89::Gap gap{};int used=0;Result path=Result::shape;
    auto start=ant::clockTicks();
    const int code=identity(c-0xd90);
    const bool eligible=code==t->foot&&code>=0&&code<3;
    const bool unknown=ai88::enabled&&t->foot>=6;
    const int i=t->foot%3;
    const auto mask=ai88::enabled?ai88::flags(c-0xd90):u8(0);
    const auto reason=!unknown||code!=t->foot?ai88::unstable:ai88::decision(c-0xd90,i,mask);
    const bool registered=unknown&&reason<=ai88::second;
    const bool trial=(eligible||registered)&&optimize&&(random&1);
    if(trial)path=attempt(c,used,gap);
    if(path!=Result::ok)native(c);
    const auto dt=ant::clockTicks()-start;
    ++b.calls;b.parts+=n;b.proxyTicks+=dt;
    if(trial)gap89::sample(0,gap.state,path==Result::ok);
    if(ai88::enabled){
        auto& f=ai88::bits[i][mask];++f.n;f.registered+=registered;
        if(unknown){
            auto& r=ai88::routes[i];
            switch(reason){
                case ai88::missing:++r.missing;return;
                case ai88::mismatch:++r.mismatch;return;
                case ai88::unstable:++r.unstable;return;
                case ai88::stale:++r.stale;return;
                case ai88::first:++r.first;break;
                case ai88::second:++r.second;break;
            }
            if(!trial){++r.old;r.oldTicks+=dt;r.oldParts+=n;return;}
            ++r.trial;r.trialTicks+=dt;r.trialParts+=n;
            switch(path){
                case Result::ok:++r.ok;r.used+=used;break;
                case Result::shape:++r.shape;break;
                case Result::mixed:++r.mixed;break;
                case Result::layout:++r.layout;break;
                case Result::numeric:++r.numeric;break;
                case Result::foreign:++r.foreign;break;
            }
            return;
        }
    }
    if(!eligible)return;
    if(!trial){++b.old;b.oldTicks+=dt;b.oldParts+=n;return;}
    ++b.trial;b.trialTicks+=dt;b.trialParts+=n;
    switch(path){
        case Result::ok:++b.ok;b.used+=used;break;
        case Result::shape:++b.shape;break;
        case Result::mixed:++b.mixed;break;
        case Result::layout:++b.layout;break;
        case Result::numeric:++b.numeric;break;
        case Result::foreign:++b.foreign;break;
    }
}
static bool install(){
    if(!valid())return false;
    Edit e[]={{site,5,(ptr)update}};
    return commitEdits(e,1,valid);
}
static void output(ProbeLog& log,u64 up,u64 span,u64 hz){
    if(!observe)return;
    ai88::output(log,up,span,hz);
    gap89::output(log,0,up,span,hz);
    char line[752];
    for(int stage=0;stage<2;stage++)for(int i=0;i<9;i++){
        auto& b=stats.bins[stage][i];if(!b.roots)continue;
        snprintf(line,sizeof line,"INFANTRY tid=%lu up=%llu span=%llu hz=%llu slot=%d role=%d state=%d n=%llu ticks=%llu peak=%llu proxy=%llu parts=%llu proxy_ticks=%llu old=%llu old_ticks=%llu old_parts=%llu trial=%llu trial_ticks=%llu trial_parts=%llu ok=%llu used=%llu shape=%llu mixed=%llu layout=%llu numeric=%llu foreign=%llu",
            GetCurrentThreadId(),up,span,hz,stage?40:32,i%3,i/3,
            b.roots,b.ticks,b.peak,b.calls,b.parts,b.proxyTicks,
            b.old,b.oldTicks,b.oldParts,b.trial,b.trialTicks,b.trialParts,
            b.ok,b.used,b.shape,b.mixed,b.layout,b.numeric,b.foreign);
        log.line(line);b={};
    }
}
}
