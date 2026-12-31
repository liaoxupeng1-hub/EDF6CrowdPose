#pragma once
#include "particle098_sites.h"

// The two game functions stay intact. Only their verified direct callers
// route here, with exactly the same call/return or tail-transfer convention.
// The caller owns the ring throughout. No persistent particle or scene data.
namespace particle98 {
using Tick=void(*)(u8*,ptr);
using Draw=void(*)(u8*);
enum Result: unsigned {empty,applied,spawn,grow,other};
static bool enabled=false,clocked=false;
static bool valid(){
    unsigned a,b,c,d;
    if(!support()||!__get_cpuid(1,&a,&b,&c,&d)||!(c&bit_SSE4_1))return false;
    for(auto x:fingerprints)if(!crowd::sig(x.location,x.size,x.hash))return false;
    for(auto x:transfers){
        const auto k=x.location;
        if(!crowd::sig(k-10,25,x.hash))return false;
        u8 raw[5];
        if(!read(base+k,raw,5)||raw[0]!=(x.jump?0xe9:0xe8)||
            i64(k)+5+get<int32_t>(raw,1)!=(x.prepare?drawEntry:tickEntry))return false;
    }
    return true;
}
template<typename T> static inline void store(u8* p,u32 k,T value){
    memcpy(p+k,&value,sizeof(T));
}
struct Ring {
    u8* self;
    u8* data;
    u64 cap,n,head;
    // Limit the specialization, not the game's allowed particle count.
    // Native code remains responsible for unconventional layouts.
    static constexpr u64 limit=65536;
    static inline bool array(const u8* p,u64 bytes){
        const auto a=uintptr_t(p);
        return a>=65536&&!(a&15)&&a<=0x7fffffffffffULL-bytes;
    }
    bool acquire(u8* v,u64 size){
        self=v;n=size;
        cap=get<u64>(v,0x188);head=get<u64>(v,0x198);
        data=get<u8*>(v,0x178);
        return n<=cap&&cap<=limit&&head<cap&&array(data,cap*128)&&separate(v,0x240,data,cap*128);
    }
};
#pragma GCC push_options
#pragma GCC target("avx,sse4.1,no-fma")
using Vec=__m128;
static inline Vec vec(const u8* p,u32 k){return get<Vec>(p,k);}
static inline Vec scalar(const u8* p,u32 k){return _mm_set_ss(get<float>(p,k));}
static inline void send(u8* p,u32 k,Vec x){store(p,k,_mm_cvtss_f32(x));}
// These operations are intentionally ordered like the native instruction.
// Avoid reassociation and FMA, including when both inputs carry NaN payloads.
static inline Vec plus1(Vec x,Vec y){
    Vec r;asm("vaddss %2,%1,%0":"=x"(r):"x"(x),"x"(y));return r;
}
static inline Vec times1(Vec x,Vec y){
    Vec r;asm("vmulss %2,%1,%0":"=x"(r):"x"(x),"x"(y));return r;
}
static inline Vec xyz(Vec v,Vec w){return _mm_blend_ps(v,w,8);}
// Select the arithmetic and traversal variants once at installation. Packed=false evaluates one scalar component at a
// time, including lane 3 so exception flags match on inactive components.
// Register moves, copies and masks do not alter the floating-point result.
enum class Op { add, sub, mul, min, max };
template<bool Packed,Op Code> static inline Vec calc(Vec x,Vec y){
    if constexpr(Packed){
        if constexpr(Code==Op::add)return plusV(x,y);
        if constexpr(Code==Op::mul)return timesV(x,y);
        if constexpr(Code==Op::sub)return _mm_sub_ps(x,y);
        if constexpr(Code==Op::min)return _mm_min_ps(x,y);
        if constexpr(Code==Op::max)return _mm_max_ps(x,y);
    }else{
        float left[4],right[4],result[4];
        _mm_storeu_ps(left,x);_mm_storeu_ps(right,y);
        #pragma GCC unroll 4
        for(int k=0;k<4;k++){
            Vec a=_mm_set_ss(left[k]),b=_mm_set_ss(right[k]),r;
            if constexpr(Code==Op::add)asm volatile("vaddss %2,%1,%0":"=x"(r):"x"(a),"x"(b));
            if constexpr(Code==Op::sub)asm volatile("vsubss %2,%1,%0":"=x"(r):"x"(a),"x"(b));
            if constexpr(Code==Op::mul)asm volatile("vmulss %2,%1,%0":"=x"(r):"x"(a),"x"(b));
            if constexpr(Code==Op::min)asm volatile("vminss %2,%1,%0":"=x"(r):"x"(a),"x"(b));
            if constexpr(Code==Op::max)asm volatile("vmaxss %2,%1,%0":"=x"(r):"x"(a),"x"(b));
            result[k]=_mm_cvtss_f32(r);
        }
        return _mm_loadu_ps(result);
    }
}
template<bool Segments,class Body> static inline void visit(const Ring& r,Body body){
    if constexpr(Segments){
        auto first=r.cap-r.head;if(first>r.n)first=r.n;
        body(r.data+r.head*128,first);
        if(first<r.n)body(r.data,r.n-first);
    }else{
        // One index per live position. No linear traversal across a wrap.
        for(u64 k=0,pos=r.head;k<r.n;++k){
            body(r.data+pos*128,1);
            if(++pos==r.cap)pos=0;
        }
    }
}
template<bool Packed> struct Step {
    Vec drag,gravity,limit;
    inline void run(u8* p,u64 n)const{
        for(;n;--n,p+=128){
            const Vec point=vec(p,0),velocity=vec(p,0x40),turn=scalar(p,0x50);
            const Vec color=calc<Packed,Op::add>(vec(p,0x60),vec(p,0x10));
            const Vec frame=_mm_min_ss(limit,plus1(scalar(p,0x74),scalar(p,0x70)));
            const Vec damped=xyz(calc<Packed,Op::mul>(drag,velocity),velocity);
            store(p,0,xyz(calc<Packed,Op::add>(point,velocity),point));
            store(p,0x10,calc<Packed,Op::max>(_mm_setzero_ps(),color));
            send(p,0x30,plus1(scalar(p,0x30),turn));
            send(p,0x34,plus1(scalar(p,0x54),scalar(p,0x34)));
            send(p,0x70,frame);
            store(p,0x38,u8(_mm_cvttss_si64(frame)));
            store(p,0x40,xyz(calc<Packed,Op::add>(gravity,damped),velocity));
            send(p,0x50,times1(turn,drag));
            store(p,0x78,u32(get<u32>(p,0x78)-1));
        }
    }
};
template<bool Packed> struct Gather {
    Vec low=_mm_set_ps(1,FLT_MAX,FLT_MAX,FLT_MAX);
    Vec high=_mm_set_ps(1,-FLT_MAX,-FLT_MAX,-FLT_MAX);
    u64 length=0;
    inline void run(u8* output,const u8* p,u64 n){
        for(;n;--n,p+=128){
            if(get<int32_t>(p,0x78)<=0)continue;
            auto dst=output+length*64;
            ++length;
            // The last seven bytes are not part of the producer output.
            // Preserve them as well as the raw alpha payload on unordered input.
            memcpy(dst,p,57);
            if(_mm_comigt_ss(scalar(p,0x1c),_mm_set_ss(1.f)))store(dst,0x1c,1.f);
            const Vec point=vec(p,0),extent=_mm_set1_ps(get<float>(p,0x34));
            low=xyz(calc<Packed,Op::min>(low,xyz(calc<Packed,Op::sub>(point,extent),point)),low);
            high=xyz(calc<Packed,Op::max>(high,xyz(calc<Packed,Op::add>(point,extent),point)),high);
        }
    }
    inline void finish(u8* v)const{
        const Vec half=_mm_set1_ps(.5f);
        const Vec center=calc<Packed,Op::mul>(half,xyz(calc<Packed,Op::add>(low,high),low));
        const Vec radius=calc<Packed,Op::mul>(half,xyz(calc<Packed,Op::sub>(high,low),high));
        const Vec epsilon=_mm_set_ps(1.f,.0001f,.0001f,.0001f);
        store(v,0x1b8,length);
        store(v,0x210,xyz(center,low));
        store(v,0x220,xyz(calc<Packed,Op::max>(radius,epsilon),high));
    }
};
template<bool Segments=true,bool Packed=true> static inline Result update(u8* v,u64 n){
    const auto extra=get<int32_t>(v,0x10);
    const bool periodic=v[0x50]!=0;
    if(extra==-1||(!periodic&&!n)){
        store(v,0x10,u32(0));
        return empty;
    }
    if(unsigned(extra)>3)return other;
    // If ANY step may emit, give the entire original call back, unchanged.
    int delay=periodic?get<int32_t>(v,0x230):0;
    if(periodic&&delay<=extra)return spawn;
    if(!n){
        store(v,0x10,u32(0));store(v,0x230,delay-1);
        return empty;
    }
    Ring ring{};
    const auto tiles=get<u32>(v,0x168);
    if(!tiles||tiles>256||!ring.acquire(v,n)||(_mm_getcsr()&0x1f80u)!=0x1f80u)return other;
    // All validation has finished. If the head expires in a later step the
    // original returns early, without advancing the delay a second time.
    const Step<Packed> step{_mm_set1_ps(get<float>(v,0x20)),vec(v,0x30),_mm_set_ss(float(tiles-1))};
    store(v,0x10,u32(0));
    for(int pass=0;pass<=extra;++pass){
        if(periodic)--delay;
        while(ring.n&&get<int32_t>(ring.data+ring.head*128,0x78)<=0){
            --ring.n;if(++ring.head==ring.cap)ring.head=0;
        }
        if(!ring.n)break;
        // Only trim the dead prefix. Interior inactive rows must still advance.
        visit<Segments>(ring,[&](u8* p,u64 count){step.run(p,count);});
    }
    if(periodic)store(v,0x230,delay);
    if(ring.n!=n){store(v,0x190,ring.n);store(v,0x198,ring.head);}
    return applied;
}
template<bool Segments=true,bool Packed=true> static inline Result prepare(u8* v,u64 n){
    if(!n)return empty; // Native preserves the previous output and AABB.
    const auto room=get<u64>(v,0x1b0);
    if(room<n)return grow; // may grow partway through; don't speculate on liveness
    u8* out=get<u8*>(v,0x1a8);
    Ring ring{};
    if(room>Ring::limit||!ring.acquire(v,n)||!Ring::array(out,room*64)||
       !separate(v,0x240,out,room*64)||!separate(ring.data,ring.cap*128,out,room*64)||
       (_mm_getcsr()&0x1f80u)!=0x1f80u)return other;
    Gather<Packed> gather;
    visit<Segments>(ring,[&](u8* p,u64 count){gather.run(out,p,count);});
    gather.finish(v);
    return applied;
}
#pragma GCC pop_options

// Per-producer counters. In Quiet no counter, timestamp or registration runs.
// The observer on the existing 5-second clock reads bounded snapshots. A
// producer never waits for a reader and writes no file. Count input rows once
// per call, not once for each repeat, nor as a count of emitted particles.
namespace stats {
constexpr int slots=256;
constexpr auto relaxed=std::memory_order_relaxed;
enum Field:unsigned{calls,idle,fast,emit,resize,unfit,rows,accepted,fastN,fastRows,fastTicks,nativeN,nativeRows,nativeTicks,num};
struct Totals{u64 a[num];};
struct Lane {
    std::atomic<u32> serial{0};
    std::atomic<u64> x[num]{};
    inline void increment(Field f,u64 d=1){
        x[f].store(x[f].load(relaxed)+d,relaxed); // one writer, snapshot reader
    }
    inline void add(Result kind,u64 n,bool sampled,u64 dt){
        const auto before=serial.load(relaxed);
        serial.store(before+1,relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        increment(calls);
        if(kind==empty)increment(idle);
        else{
            increment(rows,n);
            if(kind==applied){
                increment(fast);increment(accepted,n);
                if(sampled){increment(fastN);increment(fastRows,n);increment(fastTicks,dt);}
            }else{
                increment(kind==spawn?emit:kind==grow?resize:unfit);
                if(sampled){increment(nativeN);increment(nativeRows,n);increment(nativeTicks,dt);}
            }
        }
        serial.store(before+2,std::memory_order_release);
    }
    bool readOut(Totals& t)const{
        for(int retry=0;retry<4;++retry){
            auto b=serial.load(std::memory_order_acquire);
            if(b&1)continue;
            for(unsigned i=0;i<num;++i)t.a[i]=x[i].load(relaxed);
            std::atomic_thread_fence(std::memory_order_acquire);
            if(b==serial.load(relaxed))return true;
        }
        return false;
    }
};
static_assert(std::atomic<u64>::is_always_lock_free);
struct alignas(64) Worker {
    std::atomic<u32> owner{0};
    u32 seed=0;
    Lane phase[2];
    inline bool pick(){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return !(seed&63);
    }
};
static Worker pool[slots];
static std::atomic<u64> lost{0};
static u64 frequency=0;
static inline Worker *find(){
    const auto id=GetCurrentThreadId();
    const unsigned h=(id*2654435761u)>>24;
    for(unsigned i=0;i<slots;++i){
        auto& w=pool[(h+i)&255];
        auto m=w.owner.load(relaxed);
        if(m==id)return &w;
        if(!m&&w.owner.compare_exchange_strong(m,id,relaxed)){
            w.seed=(id*0x5bd1e995u)|1u;
            return &w;
        }
    }
    lost.fetch_add(1,relaxed);return nullptr;
}
static inline u64 now(){
    LARGE_INTEGER x{};QueryPerformanceCounter(&x);
    return u64(x.QuadPart);
}
static std::atomic_flag writing=ATOMIC_FLAG_INIT;
static Totals last[slots][2]{};
static void output(ProbeLog& log,u64 up){
    if(writing.test_and_set(std::memory_order_acquire))return;
    Totals sums[2]{};unsigned busy[2]{},threads[2]{};
    for(int j=0;j<slots;++j){
        if(!pool[j].owner.load(relaxed))continue;
        for(int p=0;p<2;++p){
            Totals t;
            if(!pool[j].phase[p].readOut(t)){++busy[p];continue;}
            auto& prev=last[j][p];
            if(t.a[calls]==prev.a[calls])continue;
            for(unsigned k=0;k<num;++k)sums[p].a[k]+=t.a[k]-prev.a[k];
            ++threads[p];prev=t;
        }
    }
    const auto missing=lost.exchange(0,relaxed);
    for(int p=0;p<2;++p){
        auto a=sums[p].a;
        if(!a[calls]&&!busy[p]&&!missing)continue;
        char b[640];
        snprintf(b,sizeof b,"PARTICLE_RING up=%llu phase=%d hz=%llu threads=%u busy=%u lost=%llu calls=%llu idle=%llu fast=%llu emit=%llu grow=%llu other=%llu rows=%llu accepted=%llu fastN=%llu fastRows=%llu fastTicks=%llu nativeN=%llu nativeRows=%llu nativeTicks=%llu",
                up,p+1,frequency,threads[p],busy[p],missing,a[calls],a[idle],a[fast],a[emit],a[resize],a[unfit],a[rows],a[accepted],a[fastN],a[fastRows],a[fastTicks],a[nativeN],a[nativeRows],a[nativeTicks]);
        log.line(b);
    }
    writing.clear(std::memory_order_release);
}
}
template<bool Rendering,bool Measure,bool Segments=true,bool Packed=true> static __attribute__((target("avx,sse4.1,no-fma"))) void route(u8* v,ptr ctx){
    const u64 n=get<u64>(v,0x190);
    stats::Worker* w=nullptr;bool sampled=false;u64 t=0;
    if constexpr(Measure){
        w=stats::find();
        sampled=w&&w->pick();
        if(sampled)t=stats::now();
    }
    Result path=Rendering?prepare<Segments,Packed>(v,n):update<Segments,Packed>(v,n);
    if(path!=applied&&path!=empty){
        if constexpr(Rendering)Draw(base+drawEntry)(v);
        else Tick(base+tickEntry)(v,ctx);
    }
    if constexpr(Measure){
        if(w)w->phase[Rendering].add(path,n,sampled,sampled?stats::now()-t:0);
    }
}
template<bool Measure,bool Segments=true,bool Packed=true>
static void submit(u8* v){route<true,Measure,Segments,Packed>(v,nullptr);}
struct Routes {ptr tick,draw;};
template<bool Segments,bool Packed>static Routes choose(bool measured){
    return measured?Routes{(ptr)route<false,true,Segments,Packed>,(ptr)submit<true,Segments,Packed>}:
                    Routes{(ptr)route<false,false,Segments,Packed>,(ptr)submit<false,Segments,Packed>};
}
static void report(ProbeLog& log,u64 up){
    if(enabled&&clocked)stats::output(log,up);
}
static bool install(bool sample,bool segments=true,bool packed=true){
    if((!segments&&!packed)||!valid())return false;
    LARGE_INTEGER f{};
    const bool measure=sample&&QueryPerformanceFrequency(&f)&&f.QuadPart>0;
    stats::frequency=u64(f.QuadPart);
    Edit edits[transferCount]{};
    const auto [tick,draw]=segments?(packed?choose<true,true>(measure):choose<true,false>(measure)):
                                    choose<false,true>(measure);
    for(int j=0;j<transferCount;++j){
        auto x=transfers[j];
        edits[j]=Edit{x.location,5,x.prepare?draw:tick};
        edits[j].tailJump=x.jump;
    }
    if(!commitEdits(edits,transferCount,valid))return false;
    clocked=measure;enabled=true;
    return true;
}
}
