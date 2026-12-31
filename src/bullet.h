#pragma once
// 0.6.2. A bullet's private list is the snapshot. No shared collector edits,
// guessed bounds, cross-shot pointer cache or physics writes. Native hit
// selection and damage settlement see the same ordered IDs, including repeats.
namespace bullet {
constexpr u32 addSite=0x232e5e,oneSite=0x2343cf,twoSites[]={0x234995,0x234baf};
constexpr u32 readerVT=0x18bc9c0,filterVT=0x18bbfc0;
constexpr int minIDs=4,maxIDs=16384;
using Split=void(*)(u8*,u8*,const u8*,const u8*,const u8*,u32);
using Both=void(*)(u8*,const u8*,const u8*,u8);
using Add=void(*)(u8*,u32);
using Property=u8**(*)(u8*,u32,u32,u64);
static bool common(){
    return crowd::sig(0xdac200,52,0x89a675ae)&&get<ptr>(base,readerVT+0x68)==base+0xdac200;
}
static bool listsOK(){
    return common()&&crowd::sig(0x234339,155,0xe9de0521)&&crowd::sig(0x234987,19,0x31636c6a)&&
       crowd::sig(0x234b9d,23,0xeb506ad4)&&crowd::sig(0x2359c0,277,0xe3dcced9)&&
       crowd::sig(0x1079d0,308,0xaa9d021c)&&crowd::sig(0xdab170,19,0x25d72738)&&
       crowd::sig(0xd93700,110,0xcc1b18b7)&&get<ptr>(base,readerVT+0x80)==base+0xdab170&&
       get<ptr>(base,filterVT+0x30)==base+0xd93700;
}
static bool groupOK(){
    return common()&&crowd::sig(0x22fe88,63,0x893eee27)&&crowd::sig(0x232aa0,978,0xe7075cf4)&&
       get<ptr>(base,0x179e128)==base+0x232aa0&&crowd::sig(0x109da0,610,0x4ce67c75)&&
       crowd::sig(0x11a9ec0,112,0x889f9aa4)&&crowd::sig(0x11ad2e0,96,0x8283f767)&&
       crowd::sig(0x108200,89,0x826678c0)&&ant::batch::valid();
}
static bool sample=false,earlyExit=false,nativeGrowth=false;
static bool compactOn=false,runsOn=false;
static bool expandOn=false;
static bool tinyOn=false;
static bool growthOK(){
    // The append helper touches just the 16-byte list at +24. It uses the
    // same grow, allocator, old size and flags as the layer filter.
    return crowd::sig(0x11a9ec0,112,0x889f9aa4)&&
        crowd::sig(0x107320,130,0x0ba6100a)&&crowd::sig(0x97c890,432,0x6c8c24ed);
}
constexpr int largeList=256,growMin=minIDs,interval=64;
struct CapacityStats {
    u64 calls,fit,partial,exhausted,rejected,avoided,grown;
};
struct Counts {u64 n,ids,ns;};
struct Record {
    u32 mixSeed;
    u64 eligible,mixed,mixedIDs,tagged;
    Counts mixTime[2][2][2];
    unsigned seed;
    u64 lists,singles,dual,validIDs,groups,parts,last;
    Counts timing[2][3][2];
    CapacityStats sizes[2];
    u64 small,smallIDs,uniform,uniformIDs,changed;
    u32 pickGroup;
    Counts expand[2][3];
    u32 tinySeed;
    Counts tiny[3][2]; // n-1, control/optimized. ids is fast-path successes.
};
static thread_local Record meter{};
static std::atomic<bool> first[3]{};
static void used(int k,u32 n){
    if(!first[k].load(std::memory_order_relaxed)&&!first[k].exchange(true)){
        const char* labels[]={"USED BulletGroups active=","USED BulletLayers single=","USED BulletLayers dual="};
        logline(labels[k],n,true);
    }
}
static void flush(){
    auto& m=meter;
    char msg[220];
    snprintf(msg,sizeof msg,"BULLET tid=%lu calls=%llu single=%llu dual=%llu fastIDs=%llu groups=%llu parts=%llu up=%llu",
        GetCurrentThreadId(),m.lists,m.singles,m.dual,m.validIDs,m.groups,m.parts,GetTickCount64());
    logline(msg);
    for(int k=0;k<2;k++)for(int j=0;j<3;j++){
        auto& a=m.timing[k][j][0];auto& b=m.timing[k][j][1];
        if(!a.n&&!b.n)continue;
        snprintf(msg,sizeof msg,"%s tid=%lu dual=%d bin=%d old=%llu,%llu,%llu new=%llu,%llu,%llu",
           (earlyExit&&j==2)?"CAPTIME":"LAYER",GetCurrentThreadId(),k,j,a.n,a.ids,a.ns,b.n,b.ids,b.ns);
        logline(msg);
    }
    for(int k=0;k<2;k++){
        auto& s=m.sizes[k];
        if(!s.calls)continue;
        snprintf(msg,sizeof msg,"CAPACITY tid=%lu dual=%d calls=%llu fit=%llu partial=%llu exhausted=%llu rejected=%llu avoided=%llu grown=%llu",
           GetCurrentThreadId(),k,s.calls,s.fit,s.partial,s.exhausted,s.rejected,s.avoided,s.grown);
        logline(msg);
    }
    if(compactOn&&m.eligible){
        ProbeLog batch;
        snprintf(msg,sizeof msg,"COMPACT tid=%lu eligible=%llu mixed=%llu ids=%llu tagged=%llu up=%llu",
          GetCurrentThreadId(),m.eligible,m.mixed,m.mixedIDs,m.tagged,GetTickCount64());
        batch.line(msg);
        for(int t=0;t<2;++t)for(int b=0;b<2;++b){
            auto& x=m.mixTime[t][b][0];auto& y=m.mixTime[t][b][1];
            if(!x.n&&!y.n)continue;
            snprintf(msg,sizeof msg,"CMPTIME tid=%lu bin=%d tagged=%d old=%llu,%llu,%llu new=%llu,%llu,%llu up=%llu",
              GetCurrentThreadId(),1+b,t,x.n,x.ids,x.ns,y.n,y.ids,y.ns,GetTickCount64());
            batch.line(msg);
        }
    }
    if(runsOn&&sample&&(m.small||m.uniform)){
        snprintf(msg,sizeof msg,"RUNS tid=%lu short=%llu short_ids=%llu uniform=%llu uniform_ids=%llu changed=%llu up=%llu",
            GetCurrentThreadId(),m.small,m.smallIDs,m.uniform,m.uniformIDs,m.changed,GetTickCount64());
        logline(msg);
    }
    if(expandOn&&sample){
        ProbeLog batch;
        for(int i=0;i<3;++i){
            auto a=m.expand[0][i],b=m.expand[1][i];
            if(!a.n&&!b.n)continue;
            snprintf(msg,sizeof msg,"EXPAND tid=%lu bin=%d prev=%llu,%llu,%llu fast=%llu,%llu,%llu up=%llu",
              GetCurrentThreadId(),i,a.n,a.ids,a.ns,b.n,b.ids,b.ns,GetTickCount64());
            batch.line(msg);
        }
    }

    if(tinyOn&&sample){
        ProbeLog batch;
        for(int j=0;j<3;++j){
            auto x=m.tiny[j][0],y=m.tiny[j][1];
            if(!x.n&&!y.n)continue;
            snprintf(msg,sizeof msg,"SHOT_TINY tid=%lu count=%d prev=%llu,%llu fast=%llu,%llu,%llu up=%llu",
              GetCurrentThreadId(),j+1,x.n,x.ns,y.n,y.ns,y.ids,GetTickCount64());
            batch.line(msg);
        }
    }
    u32 mixSeed=m.mixSeed,pickGroup=m.pickGroup,tinySeed=m.tinySeed;
    unsigned seed=m.seed;m={};m.seed=seed;m.mixSeed=mixSeed;m.last=GetTickCount64();
    m.pickGroup=pickGroup;
    m.tinySeed=tinySeed;
}
static inline u8* reader(){
    auto sys=get<u8*>(base,ant::systemPtr);
    if(!sys)return nullptr;
    auto h=get<u8*>(sys,0x68);
    return h&&get<ptr>(h,0x20)==base+readerVT?h+0x20:nullptr;
}
struct IDs {u32* p;int size;u32 flags;};
static_assert(sizeof(IDs)==16);
static int capacity(const IDs& a){return int(a.flags&0x3fffffff);}
static void length(u8* a,int n){memcpy(a+8,&n,4);}
// Only the final call of the game's specialized bullet collector. All
// earlier shooter, penetration and projectile-specific tests still run.
struct Flat {
    u8* group;
    u32 ids[64];
};
static __attribute__((noinline)) int flatten(void* p){
    auto& f=*static_cast<Flat*>(p);
    auto h=get<u8*>(f.group,160);
    if(!ant::aligned(h))return -1;
    int count=0;
    auto node=get<u8*>(h,0);
    for(int k=0;node!=h;k++){
        if(k>=64||!ant::aligned(node))return -1;
        if(node[160]){
            auto body=get<u8*>(node,16);
            if(!ant::aligned(body))return -1;
            f.ids[count++]=get<u32>(body,0xf0);
        }
        node=get<u8*>(node,0);
    }
    return count;
}
#include "shot080.h"
template<bool Fast>
static bool flattenMode(u8* receiver,u32 id){
    if(get<ptr>(receiver,0)!=base+0x179e128||get<u16>(receiver,40)!=0x0100||
       get<ptr>(receiver,48)||receiver[56]||get<ptr>(receiver,128)||
       uintptr_t(get<ptr>(receiver,136))+0x800!=uintptr_t(receiver))return false;
    auto list=get<IDs>(receiver,24);
    if(!list.p||list.size<0||list.size>=capacity(list)||(uintptr_t(list.p)&3))return false;
    auto r=reader();
    if(!r||get<ptr>(base,readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,readerVT+0xe8)!=base+0xdab360)return false;
    // Re-resolve the generation, live handle and group here. No group data
    // survives this invocation or a settlement, even for identical IDs.
    auto sys=get<u8*>(base,ant::systemPtr);
    u8** slot;
    if constexpr(Fast){
        if(!resolveGroup(r,sys,id,slot))return false;
    }else{
        auto h=ant::Body(base+0x11ad2e0)(sys+16,id);
        if(!h||get<u8*>(h,0x100)!=sys+16||get<u32>(h,0xf0)!=id)return false;
        slot=Property(base+0xdab360)(r,id,1,8);
    }
    if(!slot){
        list.p[list.size]=id;
        length(receiver+24,list.size+1);
        return true;
    }
    Flat f;
    f.group=get<u8*>(reinterpret_cast<u8*>(slot),0);
    if(!ant::aligned(f.group))return false;
    int n=ant::checked(nullptr,flatten,&f);
    if(n<0||n>capacity(list)-list.size)return false;
    if(n)memcpy(list.p+list.size,f.ids,size_t(n)*4);
    length(receiver+24,list.size+n);
    if(logging&&n){++meter.groups;meter.parts+=n;used(0,n);}
    return true;
}
// When sampled, use exactly one of the two local collector implementations.
// Count non-group, expanded group and native fallback independently. Keep
// this timing outside the following layer filters and their random sequence.
static __attribute__((noinline)) void compareExpansion(u8* receiver,u32 id,bool fast){
    auto groups=meter.groups,parts=meter.parts;
    u64 start=ant::clockTicks();
    bool ok=fast?flattenMode<true>(receiver,id):flattenMode<false>(receiver,id);
    if(!ok)Add(base+0x109da0)(receiver,id);
    u64 elapsed=ant::clockTicks()-start;
    LARGE_INTEGER freq;
    if(!QueryPerformanceFrequency(&freq)||freq.QuadPart<=0)return;
    auto& row=meter.expand[int(fast)][!ok?2:groups!=meter.groups?1:0];
    ++row.n;
    if(ok&&meter.parts>=parts)row.ids+=meter.parts-parts;
    const auto hz=u64(freq.QuadPart);
    row.ns+=elapsed/hz*1000000000ull+(elapsed%hz)*1000000000ull/hz;
}
static void append(u8* receiver,u32 id){
    if(expandOn&&sample){
        auto& rng=meter.pickGroup;
        if(!rng)rng=0x50bb7d2fu^GetCurrentThreadId();
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        if(!(rng&63u))return compareExpansion(receiver,id,(rng&64u)!=0);
    }
    if(expandOn?flattenMode<true>(receiver,id):flattenMode<false>(receiver,id))return;
    Add(base+0x109da0)(receiver,id);
}
#include "shot_owner083.h"
// Match the original reader and group collision filter. No class or team
// is dropped. The common ungrouped test is a lookup in a live 32-bit mask.
struct Layer{
    static constexpr u32 tag=0x7fff8000u;
    u32 query,mask;
    Layer(u8* f,u32 q):query(q),mask(get<u32>(f,36+4*(q&31))){}
    __attribute__((always_inline)) inline bool accepts(u32 other) const{
        if(!(query&tag)||((query^other)&tag))return (mask&(1u<<(other&31)))!=0;
        auto own=(query>>5)&31,skip=(query>>10)&31;
        auto peer=(other>>5)&31,ignore=(other>>10)&31;
        return own!=ignore&&peer!=skip;
    }
};
struct alignas(64) Temporary {u32 ray[maxIDs],sphere[maxIDs];};
// Use caller-local storage for short queries. This avoids a separate
// thread-local scratch lookup. Both destinations stay private until the
// full list has been read. The same growth and nested-call rules apply.
struct Short {u32 ray[64],sphere[64];};
static thread_local Temporary scratch;
static thread_local bool publishing;
// Never supply plugin memory to the game's allocator. Fill the original
// array up to each boundary, then let the native append perform that one
// insertion. The allocation can move and return any usable capacity.
static void publish(u8* dst,const u32* src,int size){
    length(dst,0);
    int at=0;
    while(at<size){
        auto d=get<IDs>(dst,0);
        int stop=capacity(d);
        if(stop>size)stop=size;
        if(stop>at){
            memcpy(d.p+at,src+at,4*size_t(stop-at));
            length(dst,stop);
            at=stop;
        }
        if(at<size)Add(base+0x11a9ec0)(dst-24,src[at++]);
    }
}
// A compacted write touches scratch only. At iteration j both cursors are
// <= j, so even the non-advancing write is inside the private arrays.
// Generation and active bits are checked immediately before reading a layer.
template<bool Compact,bool Plain=false,class Buffer>
static __attribute__((always_inline)) inline void collectDual(const IDs& src,u8* bodies,u32 count,
            Layer ray,Layer sphere,Buffer& out,int begin,int end,int& a,int& b){
    for(int j=begin;j<end;++j){
        u32 id=src.p[j],slot=id&0x00ffffffu;
        if(slot>=count||slot==0x00ffffffu)continue;
        auto body=bodies+size_t(slot)*176;
        if(!(body[84]&3)||get<u32>(body,80)!=id)continue;
        auto key=get<u32>(body,140);
        if constexpr(Compact){
            out.ray[a]=id;out.sphere[b]=id;
            if constexpr(Plain){
                a+=(ray.mask>>(key&31))&1;
                b+=(sphere.mask>>(key&31))&1;
            }else{
                a+=int(ray.accepts(key));
                b+=int(sphere.accepts(key));
            }
        }else if constexpr(Plain){
            if(ray.mask&(1u<<(key&31)))out.ray[a++]=id;
            if(sphere.mask&(1u<<(key&31)))out.sphere[b++]=id;
        }else{
            if(ray.accepts(key))out.ray[a++]=id;
            if(sphere.accepts(key))out.sphere[b++]=id;
        }
    }
}
// 0.7.0. Classify the prefix once, just like the legacy path. A partially
// filled prefix predicts less predictable branches, but never changes the
// predicate. A stale or inactive body can only change this performance hint.
// Timed old/new trials each classify a single suffix with the selected arm.
// Both exclude the prefix, publication, growth and the native fallback.
constexpr int compactMin=64,tagMin=largeList,lead=16;
static_assert(0<lead&&lead<compactMin&&compactMin<=tagMin&&tagMin<=maxIDs);
static_assert(sizeof(Short::ray)/sizeof(u32)==compactMin);
// The first 16 IDs may all come from one enemy. A uniform prefix does not
// predict the rest. Only specialize on immutable query masks. The original
// layer, generation and active flags are still read once for every valid ID.
static __attribute__((noinline,noclone,aligned(64))) void runs(const IDs& src,u8* bodies,u32 count,Layer ray,Layer sphere,
                        Temporary& out,int& a,int& b){
    const int end4=src.size&~3;
    for(int j=lead;j<end4;j+=4){
        for(int k=j;k<j+4;++k){
            u32 id=src.p[k],slot=id&0x00ffffffu;
            if(slot>=count||slot==0x00ffffffu)continue;
            auto body=bodies+size_t(slot)*176;
            if(!(body[84]&3)||get<u32>(body,80)!=id)continue;
            auto key=get<u32>(body,140);
            if(ray.mask&(1u<<(key&31)))out.ray[a++]=id;
            if(sphere.mask&(1u<<(key&31)))out.sphere[b++]=id;
        }
    }
    collectDual<false,true>(src,bodies,count,ray,sphere,out,end4,src.size,a,b);
    if(sample){
        ++meter.uniform;
        meter.uniformIDs+=src.size;
        meter.changed+=(a>0&&a<src.size)||(b>0&&b<src.size);
    }
}
static __attribute__((noinline,noclone)) void compactDual(const IDs& src,u8* bodies,u32 count,
        Layer ray,Layer sphere,Temporary& out,int& a,int& b,bool plain){
    collectDual<false>(src,bodies,count,ray,sphere,out,0,lead,a,b);
    const bool mixed=(a>0&&a<lead)||(b>0&&b<lead);
    bool timed=false,control=false;
    if(sample){
        ++meter.eligible;
        if(mixed){
            ++meter.mixed;meter.mixedIDs+=src.size;
            if(!plain)++meter.tagged;
            if(!meter.mixSeed)meter.mixSeed=0xd31ce769u^GetCurrentThreadId();
            timed=ant::select(meter.mixSeed,63);
            control=timed&&(meter.mixSeed&64);
        }
    }
    auto start=timed?ant::clockTicks():0;
    if(!mixed&&runsOn&&plain)
        runs(src,bodies,count,ray,sphere,out,a,b);
    else if(!mixed||control)
        collectDual<false>(src,bodies,count,ray,sphere,out,lead,src.size,a,b);
    else if(plain)
        collectDual<true,true>(src,bodies,count,ray,sphere,out,lead,src.size,a,b);
    else
        collectDual<true>(src,bodies,count,ray,sphere,out,lead,src.size,a,b);
    if(timed){
        auto delta=ant::clockTicks()-start;
        LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
        auto& ref=meter.mixTime[!plain][src.size>=largeList][!control];
        ++ref.n;ref.ids+=src.size-lead;ref.ns+=u64(delta*1e9/hz.QuadPart);
    }
}

static bool destination(const IDs& d,const IDs& src){
    return (!capacity(d)||d.p)&&!(uintptr_t(d.p)&3)&&
        separate(d.p,size_t(capacity(d))*4,src.p,4*size_t(src.size));
}
template<bool Dual,bool Segmented=false,bool Reuse=false,bool ShortRun=false>
static bool filter(u8* sphere,u8* input,const u8* from,const u8* to,u32 q,int* visited=nullptr,bool allowCompact=true){
    auto a=get<IDs>(input,0);
    if(a.size<minIDs||a.size>maxIDs||a.size>capacity(a)||!a.p||(uintptr_t(a.p)&3))return false;
    auto destinationB=get<IDs>(sphere,0);
    if(!destination(destinationB,a))return false;
    IDs destinationA{};
    if constexpr(Dual){
        destinationA=get<IDs>(sphere-16,0);
        if(!destination(destinationA,a)||!from||!to||
           !separate(destinationA.p,size_t(capacity(destinationA))*4,
                     destinationB.p,size_t(capacity(destinationB))*4))return false;
    }
    auto r=reader();
    auto root=get<u8*>(base,0x20b2970);
    if(!r||!root||get<ptr>(base,readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,readerVT+0x80)!=base+0xdab170)return false;
    auto f=get<u8*>(root,8);
    if(!f||get<ptr>(f,0)!=base+filterVT||get<ptr>(base,filterVT+48)!=base+0xd93700)return false;
    auto bodies=get<u8*>(r,24);
    auto count=get<u32>(r,32);
    if(!bodies||count>0x1000000)return false;
    Short small;
    auto& tmp=[&]() -> auto& { if constexpr(ShortRun)return small; else return scratch; }();
    Layer second(f,q),firstLayer(f,Dual?get<u32>(input,0x78):q);
    int i1=0,i2=0;
    // One validation and one layer read per ID even for two output lists.
    // Keep order and multiplicity. No output writes during classification.
    int j=0,stop=a.size;
    if constexpr(Segmented){
        // Each input adds at most one ID to each list. The earliest
        // possible overflow is the smaller capacity plus one.
        int free=capacity(destinationB);
        if constexpr(Dual)if(free>capacity(destinationA))free=capacity(destinationA);
        if(free<a.size)stop=free+1;
    }
    const bool plain=!((firstLayer.query|second.query)&Layer::tag);
    if constexpr(ShortRun){
        static_assert(!Segmented&&Dual);
        if(a.size>=compactMin)return false;
        if(plain)collectDual<false,true>(a,bodies,count,firstLayer,second,tmp,0,a.size,i1,i2);
        else collectDual<false>(a,bodies,count,firstLayer,second,tmp,0,a.size,i1,i2);
        if(!Reuse&&(i2>capacity(destinationB)||i1>capacity(destinationA)))return false;
    }else if(Dual&&!Segmented&&a.size>=compactMin&&compactOn&&allowCompact&&
       (a.size>=tagMin||plain)){
        compactDual(a,bodies,count,firstLayer,second,tmp,i1,i2,plain);
        if(!Reuse&&(i2>capacity(destinationB)||i1>capacity(destinationA)))return false;
    }else{
        for(;;){
            for(;j<stop;++j){
                u32 id=a.p[j],slot=id&0x00ffffffu;
                if(slot>=count||slot==0x00ffffffu)continue;
                auto b=bodies+size_t(slot)*176;
                if(!(b[84]&3)||get<u32>(b,80)!=id)continue;
                auto key=get<u32>(b,140);
                if constexpr(Dual)if(firstLayer.accepts(key))tmp.ray[i1++]=id;
                if(second.accepts(key))tmp.sphere[i2++]=id;
            }
            if constexpr(!Reuse)if(i2>capacity(destinationB)||i1>capacity(destinationA)){
                // Private scratch only. Leave both destinations, metadata and
                // growth decisions untouched for the original implementation.
                if constexpr(Segmented){if(visited)*visited=j;}
                return false;
            }
            if constexpr(!Segmented)break;
            if(j>=a.size)break;
            stop=j+interval<a.size?j+interval:a.size;
        }
    }
    if constexpr(Reuse){
        if(i2>capacity(destinationB)||i1>capacity(destinationA)){
            if(uintptr_t(sphere)!=uintptr_t(input)+0xc0||
                (destinationB.p&&destinationB.p==destinationA.p))return false;
            // From this point the result is final. Nested calls made by a
            // grow callback must not disturb this thread's pending IDs.
            publishing=true;
            struct Clear{~Clear(){publishing=false;}} clear;
            if constexpr(Dual){
                auto core=input-0x818;
                length(sphere-16,0);length(sphere,0);
                memcpy(core+0x8a0,from,16);memcpy(core+0x8b0,to,16);
                core[0x8c0]=1;core[0x8c1]=1;
                publish(sphere-16,tmp.ray,i1);
            }
            publish(sphere,tmp.sphere,i2);
            if(visited)*visited=-1;
            return true;
        }
    }
    if constexpr(Dual){
        auto core=input-0x818;
        memcpy(core+0x8a0,from,16);memcpy(core+0x8b0,to,16);
        core[0x8c0]=1;core[0x8c1]=1;
        if(i1)memcpy(destinationA.p,tmp.ray,4*size_t(i1));
        length(sphere-16,i1);
    }
    if(i2)memcpy(destinationB.p,tmp.sphere,4*size_t(i2));
    length(sphere,i2);
    return true;
}
template<bool Dual,class Original>
static void dispatch(u8* out,u8* in,const u8* from,const u8* to,u32 key,Original stock){
    int n=get<int>(in,8);
    if(n<minIDs||n>maxIDs||publishing)return stock();
    bool timed=false,control=false;
    u64 start=0;
    if(sample){
        if(!meter.seed)meter.seed=0x824adb13u^GetCurrentThreadId();
        auto& x=meter.seed;x^=x<<13;x^=x>>17;x^=x<<5;
        timed=(x&63)==0;control=timed&&(x&64);
        if(timed)start=ant::clockTicks();
    }
    // For large requests the control is the original 0.6.1 full scan.
    // Keep the compact path out of this original control arm.
    // All other sample bins still compare against native filtering.
    const bool big=earlyExit&&n>=largeList;
    const bool watch=big||(nativeGrowth&&n>=growMin);
    bool uncertain=watch&&!control&&(capacity(get<IDs>(out,0))<n||
                     (Dual&&capacity(get<IDs>(out-16,0))<n));
    int visited=0;
    bool ok;
    if(Dual&&n<compactMin&&runsOn&&!control){
        ok=uncertain?filter<true,false,true,true>(out,in,from,to,key,&visited):
                     filter<true,false,false,true>(out,in,from,to,key);
        if(ok&&sample){++meter.small;meter.smallIDs+=n;}
    }else if(uncertain){
        ok=nativeGrowth?filter<Dual,false,true>(out,in,from,to,key,&visited):
                        filter<Dual,true>(out,in,from,to,key,&visited);
    }else ok=(!control||big)&&filter<Dual>(out,in,from,to,key,nullptr,!control);
    if(!ok)stock();
    if(timed){
        u64 delta=ant::clockTicks()-start;
        LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);
        auto& row=meter.timing[int(Dual)][n<64?0:n<256?1:2][control?0:1];
        ++row.n;row.ids+=n;row.ns+=u64(delta*1e9/hz.QuadPart);
    }
    if(logging){
        if(big&&!control){
            auto& s=meter.sizes[int(Dual)];
            ++s.calls;
            if(visited<0)++s.grown;
            else if(ok)++s.fit;
            else if(visited>0&&visited<n){++s.partial;s.avoided+=n-visited;}
            else if(visited==n)++s.exhausted;
            else ++s.rejected;
        }
        if(ok){used(Dual?2:1,u32(n));++(Dual?meter.dual:meter.singles);meter.validIDs+=n;}
        if((++meter.lists&1023)==0&&GetTickCount64()-meter.last>=5000)flush();
    }
}
static void single(u8* out,u8* in,const u8* from,const u8* to,const u8* ext,u32 key){
    dispatch<false>(out,in,from,to,key,[&]{Split(base+0x1079d0)(out,in,from,to,ext,key);});
}
static void dual(u8* core,const u8* from,const u8* to,u8 flag){
    auto stock=[&]{Both(base+0x2359c0)(core,from,to,flag);};
    if(flag!=1)return stock();
    dispatch<true>(core+0x8d8,core+0x818,from,to,get<u32>(core,0x894),stock);
}
#include "shot081.h"
#include "short_probe082.h"
// Independent transactions. The shared addBody, its vtable and the global
// filtering functions remain unchanged for every other reader, including mods.
static bool installGroups(){
    Edit entries[]={{addSite,5,(ptr)append}};
    return groupOK()&&commitEdits(entries,1,groupOK);
}
static bool installLayers(){
    auto paired=emptyOnly?only089:tinyOn?tinyDual:dual;
    Edit entries[]={{oneSite,5,(ptr)single},{twoSites[0],5,(ptr)paired},{twoSites[1],5,(ptr)paired}};
    if(shortProbe::enabled){
        entries[1].handler=emptyOnly?(ptr)shortProbe::only089<0>:(ptr)shortProbe::capture<0>;
        entries[2].handler=emptyOnly?(ptr)shortProbe::only089<1>:(ptr)shortProbe::capture<1>;
    }
    auto valid=[](){return listsOK()&&(!nativeGrowth||growthOK());};
    return valid()&&commitEdits(entries,3,valid);
}
}
