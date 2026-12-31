#pragma once
// Only the three selected callers are changed. Whole-object fallback when
// live rigid bodies (mode 2) and plain matrix nodes are mixed.
namespace proxy {
constexpr u32 sites[]={0x4a985c,0x496b98,0x496cab};
constexpr int maxNodes=1024;
static bool valid(){
    using crowd::sig;
    return sig(0x4a9800,115,0xd02769a6)&&sig(0x496b30,411,0x4af8b288)&&
           sig(0x6ed800,1170,0x5baf1021)&&sig(0x511c0,758,0xfd55aae2)&&
           sig(0x109b50,42,0x2e78e3b8)&&sig(0x109b80,531,0x87a061)&&
           sig(0xdac5b0,3,0x9b77e60d)&&sig(0xdb04b0,3,0x9b77e60d);
}
struct alignas(32) Matrix{float v[16];};
struct Input {const float *local,*world;};
struct Snapshot { Matrix local,world; };
template<int N> struct Batch {Input inputs[N];u8* nodes[N];Matrix results[N];};
static Batch<maxNodes> large;
static std::atomic_flag taken=ATOMIC_FLAG_INIT;
#ifdef FIXTURE
static thread_local unsigned fast=0,slow=0;
static std::atomic<unsigned> assisted{};
#endif
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static inline void compose(const Input& src,Matrix& dst){
    auto rows=reinterpret_cast<const __m128*>(src.world);
    auto a=_mm256_broadcast_ps(rows),b=_mm256_broadcast_ps(rows+1);
    auto c=_mm256_broadcast_ps(rows+2),d=_mm256_broadcast_ps(rows+3);
    for(int i=0;i<16;i+=8){
        auto m=_mm256_loadu_ps(src.local+i);
        auto sum=plusV(timesV(_mm256_permute_ps(m,85),b),timesV(_mm256_permute_ps(m,0),a));
        sum=plusV(sum,timesV(_mm256_permute_ps(m,170),c));
        _mm256_store_ps(dst.v+i,plusV(sum,timesV(_mm256_permute_ps(m,255),d)));
    }
}
struct Vec {__m128 x,y,z;};
static inline Vec cross(Vec a,Vec b){
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static inline bool norm(Vec& v){
    auto d=plusV(plusV(v.y*v.y,v.x*v.x),v.z*v.z);
    if(_mm_movemask_ps(_mm_and_ps(_mm_cmpgt_ps(d,_mm_setzero_ps()),_mm_cmple_ps(d,_mm_set1_ps(FLT_MAX))))!=15)
        return false;
    auto r=_mm_sqrt_ps(d);
    v={v.x/r,v.y/r,v.z/r};
    return true;
}
static inline Vec gather(Matrix* m,int offset,__m128& w){
    __m128 a=_mm_load_ps(m[0].v+offset),b=_mm_load_ps(m[1].v+offset);
    __m128 c=_mm_load_ps(m[2].v+offset),d=_mm_load_ps(m[3].v+offset);
    _MM_TRANSPOSE4_PS(a,b,c,d);w=d;
    return {a,b,c};
}
static inline void store(Matrix* m,int offset,Vec v,__m128 w){
    _MM_TRANSPOSE4_PS(v.x,v.y,v.z,w);
    _mm_store_ps(m[0].v+offset,v.x);_mm_store_ps(m[1].v+offset,v.y);
    _mm_store_ps(m[2].v+offset,v.z);_mm_store_ps(m[3].v+offset,w);
}
// Components for four neighboring parts run in four lanes. Preserve row W,
// translation, division and addition order; no reciprocal approximation.
static bool compute(const Input* in,Matrix* out,int count){
    for(int i=0;i<count;i+=4){
        Matrix* group=out+i;
        for(int k=0;k<4;k++){
            if(i+k<count)compose(in[i+k],group[k]);
            else group[k]=group[0]; // private scratch rounded up to four
        }
        __m128 wx,wy,wz;
        Vec x=gather(group,0,wx),z=gather(group,8,wz);
        wy=_mm_setr_ps(group[0].v[7],group[1].v[7],group[2].v[7],group[3].v[7]);
        if(!norm(x))return false;
        Vec y=cross(z,x);
        if(!norm(y))return false;
        z=cross(x,y);
        if(!norm(z))return false;
        store(group,0,x,wx);store(group,4,y,wy);store(group,8,z,wz);
    }
    return true;
}
#pragma GCC pop_options

#include "wide.h"
#include "proxy_repeat.h"
#include "matrix095.h"
#include "proxy_pack.h"
#include "proxy_probe.h"

// Optional large-object worker. The helper owns no native pointers and never
// calls game code. Cancellation before claiming means the caller runs both halves.
struct Assist {
    Snapshot copy[maxNodes/2];
    Input in[maxNodes/2];
    Matrix out[maxNodes/2];
    int count;
    unsigned mxcsr;
    std::atomic<unsigned> state{}; // idle, offered, claimed, done, failed
    PTP_WORK work{};
};
static Assist aux;
static void CALLBACK processPart(PTP_CALLBACK_INSTANCE,void*,PTP_WORK){
    unsigned expected=1;
    if(!aux.state.compare_exchange_strong(expected,2))return;
    auto saved=_mm_getcsr();_mm_setcsr(aux.mxcsr);
    bool success=compute(aux.in,aux.out,aux.count);
    _mm_setcsr(saved);
#ifdef FIXTURE
    ++assisted;
#endif
    aux.state.store(success?3u:4u,std::memory_order_release);
}
static void initialize(){
    for(int i=0;i<maxNodes/2;i++)aux.in[i]={aux.copy[i].local.v,aux.copy[i].world.v};
    aux.work=CreateThreadpoolWork(processPart,nullptr,nullptr);
}
static bool split(Batch<maxNodes>& b,int n){
    int half=(n/8)*4;
    for(int i=0;i<half;i++){
        memcpy(&aux.copy[i].local,b.inputs[i].local,64);
        memcpy(&aux.copy[i].world,b.inputs[i].world,64);
    }
    aux.mxcsr=_mm_getcsr();aux.count=half;aux.state.store(1,std::memory_order_release);
    SubmitThreadpoolWork(aux.work);
    bool ok=compute(b.inputs+half,b.results+half,n-half);
    WaitForThreadpoolWorkCallbacks(aux.work,TRUE);
    unsigned done=aux.state.exchange(0);
    if(!ok)return false;
    if(done==1)return compute(b.inputs,b.results,half);
    if(done!=3)return false;
    memcpy(b.results,aux.out,half*sizeof(Matrix));
    return true;
}

// Per-thread index only, keyed by current part count. Never retain a game
// pointer, an activation bit, a callback result or a matrix across updates.
static thread_local u16 rigidAt[maxNodes+1]{};
template<bool learn,int N> static inline bool scanParts(u8* data,int n,Batch<N>& b,int& used,
                                                       int begin,int end,probe::LateSample* sample){
    auto part=data+192*begin;
    for(int i=begin;i<end;++i,part+=192){
        if(!part[0xa4])continue;
        auto mode=get<int>(part,0x9c);
        if(mode==2){
            if constexpr(learn){
                if(lateHint&&i>=8)rigidAt[n]=u16(i);
                if(sample){sample->rigid=i;sample->prepared=used;}
            }
            return false;
        }
        if(mode!=1)continue;
        auto bind=get<u8*>(part,8);
        auto node=get<u8*>(part,0xb0);
        if(!bind||!node||(uintptr_t(node)&15))return false;
        auto indirect=get<u8*>(bind,64);
        if(!indirect)return false;
        auto bone=get<u8*>(indirect,0);
        if(!bone)return false;
        b.inputs[used]={reinterpret_cast<float*>(bind),reinterpret_cast<float*>(bone+176)};
        b.nodes[used++]=node;
    }
    return true;
}
template<int N> static bool prepare(u8* part,int n,Batch<N>& b,int& used){
    used=0;
    return scanParts<false>(part,n,b,used,0,n,nullptr)&&used>=4;
}
// A hint is allowed to force the complete original path only. For a target
// on another page, scan all earlier pages normally. Probe the flag and mode
// only on the page containing the next flag the normal scan would access.
// A failed check resumes the ordered scan without omitting or repeating slots.
template<int N> static bool prepareHint(u8* data,int n,Batch<N>& b,int& used,probe::LateSample* s){
    used=0;
    if(!data||n<4||n>N||n>maxNodes)return false;
    int first=0;
    if(lateHint&&n>8){
        auto& index=rigidAt[n];
        const int i=index;
        if(i>=8&&i<n){
            if(s)s->armed=true;
            if(!s||s->arm){
                const auto flag=uintptr_t(data)+0xa4;
                const auto end=flag+192u*i;
                const auto page=end&~uintptr_t(4095u);
                const int start=page>flag?int((page-flag+191u)/192u):0;
                // Both the mode dword and the flag must fit on that page.
                if((end&4095u)>=8&&i-start>=8){
                    if(start&&!scanParts<true>(data,n,b,used,0,start,s))return false;
                    first=start;
                    const auto part=data+i*192;
                    if(s)s->checked=true;
                    if(part[0xa4]&&get<int>(part,0x9c)==2){
                        if(s)s->hit=true;
                        return false;
                    }
                    index=0;
                }
            }
        }
    }
    if(!scanParts<true>(data,n,b,used,first,n,s))return false;
    if(used>=4)return true;
    if(s)s->small=true;
    return false;
}
template<int N> static inline bool prepareAttempt(u8* data,int n,Batch<N>& b,int& used,probe::Sample* sample){
    if(!sample)return lateHint?prepareHint(data,n,b,used,nullptr):prepare(data,n,b,used);
    auto& h=sample->hint;
    // Independent from the NodeBodyPrefetch bit. A control sample observes the
    // same index state but follows the normal ordered path.
    h.arm=lateHint&&(probe::local.seed&2048u);
    const auto a=probe::clock();
    bool ok=prepareHint(data,n,b,used,&h);
    h.ticks=probe::clock()-a;
    h.timed=true;
    h.invalid=!ok&&!h.hit&&!h.small&&h.rigid<0;
    return ok;
}
template<int N> static bool attempt(u8* c,u8* data,int n,Batch<N>& b,probe::Sample* sample=nullptr){
    static_assert(N%8==0);
    int count;
    if(!prepareAttempt(data,n,b,count,sample))return false;
    const auto csr=_mm_getcsr();
    if((csr&0x1f80)!=0x1f80)return false;
    bool ok;
    auto route=probe::four;
    const bool parallel=N==maxNodes&&count>=256&&aux.work;
    // Keep the old path for 8..12. A single complete octet plus <=4
    // residual nodes gives the new interleaving no opportunity to win.
    const bool packed=packEnabled&&(count>=16||(wideTail&&count%8>=5));
    if(wideEnabled&&!parallel&&(count>=8||packed)){
        route=packed?probe::packed:probe::wide;
        ok=packed?pack::run(b.inputs,b.results,b.nodes,count):repeat::run(b.inputs,b.results,count);
        if(ok&&logging&&count>=8)usage::once(usage::wide,u32(count));
    }else if constexpr(N==maxNodes){
        if(parallel)route=probe::split;
        ok=parallel?split(b,count):compute(b.inputs,b.results,count);
    }else ok=compute(b.inputs,b.results,count);
    if(!ok){_mm_setcsr(csr);return false;}
    // No native writes before every result is ready. Later parts pointing
    // to the same node still win. All physics callbacks run on the caller.
    if(route!=probe::packed)
        for(int i=0;i<count;i++)memcpy(b.nodes[i]+96,b.results+i,64);
    if(sample){
        sample->active=count;
        sample->route=route;
        sample->middle=probe::clock();
    }
    if(nodes::bodyHints&&route==probe::packed&&count>=16&&count<=64){
        // A/B only within the existing sparse proxy timing sample.
        const nodes::Feed hint{b.nodes,count,sample?&sample->bodyArm:nullptr,
                               !sample||((probe::local.seed&256u)!=0)};
        nodes::finishProxy(c+0x110,sample!=nullptr,&hint);
    }else nodes::finishProxy(c+0x110,sample!=nullptr);
    return true;
}
static __attribute__((noinline)) bool big(u8* c,u8* data,int n,probe::Sample* sample){
    if(taken.test_and_set(std::memory_order_acquire))return false;
    bool ok=attempt(c,data,n,large,sample);
    taken.clear(std::memory_order_release);
    return ok;
}
// Keep the 64-slot buffer out of the common <=32-slot stack frame.
static __attribute__((noinline)) bool medium(u8* c,u8* data,int n,probe::Sample* sample){
    Batch<64> b;
    return attempt(c,data,n,b,sample);
}
static void processOne(u8* c,probe::Sample* sample){
    u64 n=get<u64>(c,0x88);
    if(sample)sample->input=n;
    auto data=get<u8*>(c,0x78);
    bool done=false;
    if(data && n>=4 && n<=maxNodes){
        if(n<=32&&packEnabled){
            Batch<32> b;
            done=attempt(c,data,int(n),b,sample);
        }else if(n<=64)done=medium(c,data,int(n),sample);
        else done=big(c,data,int(n),sample);
    }
#ifdef FIXTURE
    if(done)++fast;else ++slow;
#endif
    if(!done)Sync(base+0x6ed800)(c);
}
static void update(u8* c){
    if(!probeOn)return processOne(c,nullptr);
    auto& t=probe::local;
    if(t.busy){
        ++t.nested;
        return processOne(c,nullptr);
    }
    t.busy=true;
    ++t.calls;
    if(probe::selected(t)){
        probe::Sample sample{};
        auto start=probe::clock();
        processOne(c,&sample);
        probe::record(t,sample,start,probe::clock());
    }else processOne(c,nullptr);
    if(!(t.calls&1023)&&t.samples){
        auto now=GetTickCount64();
        if(now-t.prev>=5000){
            const auto after=_mm_getcsr();
            probe::report(t,now);
            _mm_setcsr(after);
        }
    }
    t.busy=false;
}
}
