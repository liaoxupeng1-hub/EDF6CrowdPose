#pragma once
// Included from bullet.h. Only the existing two paired post-query sites.
// Every call still runs the game's full shape cast. Its private answer is
// consumed once for both layer lists when there is no callback or growth.
static_assert(minIDs==4);
static bool pairRoom=false,emptyOnly=false;
static inline void putTiny(u32* dst,const u32* src,int n){
    if(n>0)dst[0]=src[0];
    if(n>1)dst[1]=src[1];
    if(n>2)dst[2]=src[2];
}
enum class Path:u32{direct,capacity,source,dest,reader,filter,needsGrowth,empty,other};
template<bool CheckAfter> static __attribute__((always_inline)) inline Path tinyClassify(u8* core,const u8* from,const u8* to,int n){
    auto source=get<IDs>(core,0x818),left=get<IDs>(core,0x8c8),right=get<IDs>(core,0x8d8);
    if constexpr(!CheckAfter)if(n>capacity(left)||n>capacity(right))return Path::capacity;
    if(!from||!to||!source.p||source.size!=n||n>capacity(source)||(uintptr_t(source.p)&3))return Path::source;
    if(!destination(left,source)||!destination(right,source)||
       !separate(left.p,size_t(capacity(left))*4,right.p,size_t(capacity(right))*4))return Path::dest;
    auto r=reader(),root=get<u8*>(base,0x20b2970);
    if(!root||!r||get<ptr>(base,readerVT+0x68)!=base+0xdac200||
       get<ptr>(base,readerVT+0x80)!=base+0xdab170)return Path::reader;
    auto f=get<u8*>(root,8),bodies=get<u8*>(r,24);
    u32 size=get<u32>(r,32);
    if(!f||!bodies||size>0x1000000u||get<ptr>(f,0)!=base+filterVT||
       get<ptr>(base,filterVT+48)!=base+0xd93700)return Path::filter;
    Layer first(f,get<u32>(core,0x890)),second(f,get<u32>(core,0x894));
    struct {u32 ray[3],sphere[3];} tmp;
    int a=0,b=0;
    collectDual<true>(source,bodies,size,first,second,tmp,0,n,a,b);
    // The experimental two-ID sample may accept small but sufficient buffers.
    // An actual shortage always returns to the complete original routine with
    // NOTHING written, including the trajectory, list lengths and flags.
    if constexpr(CheckAfter)if(a>capacity(left)||b>capacity(right))return Path::needsGrowth;
    // All validation is complete. Publish just the accepted prefix of each
    // output. Both counts can be zero even when the raw list was nonempty.
    memcpy(core+0x8a0,from,16);
    memcpy(core+0x8b0,to,16);
    core[0x8c0]=core[0x8c1]=1;
    putTiny(left.p,tmp.ray,a);
    length(core+0x8c8,a);
    putTiny(right.p,tmp.sphere,b);
    length(core+0x8d8,b);
    return Path::direct;
}
static __attribute__((always_inline)) inline bool tinyLists(u8* core,const u8* from,const u8* to,int n){
    // Two raw handles do not imply two output handles in BOTH lists.
    // Only the right side may be short. Validate both counts before the
    // first write. Any miss leaves the original inputs intact for Both.
    if(pairRoom&&n==2&&capacity(get<IDs>(core,0x8c8))>=2&&capacity(get<IDs>(core,0x8d8))<2)
        return tinyClassify<true>(core,from,to,2)==Path::direct;
    return tinyClassify<false>(core,from,to,n)==Path::direct;
}
static __attribute__((noinline)) void timeTiny(u8* core,const u8* from,const u8* to,int n,bool fast){
    auto start=ant::clockTicks();
    bool accepted=fast&&tinyLists(core,from,to,n);
    if(!accepted)Both(base+0x2359c0)(core,from,to,1);
    auto delta=ant::clockTicks()-start;
    LARGE_INTEGER hz;
    if(!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0)return;
    auto& v=meter.tiny[n-1][fast];
    ++v.n;v.ids+=accepted;
    v.ns+=delta*1000000000ull/u64(hz.QuadPart);
}
static __attribute__((always_inline)) inline void writeEmpty(u8* core,const u8* to){
    // Empty cast advances the saved endpoint. No change to 0x8c0 or
    // the previous nonempty trajectory, even if both outputs are stale.
    core[0x8c1]=0;
    length(core+0x8c8,0);
    length(core+0x8d8,0);
    memmove(core+0xb80,to,16);
}
template<bool LegacyProbe>static void runTiny(u8* core,const u8* from,const u8* to,u8 flag){
    int n=get<int>(core,0x820);
    if(flag!=1||unsigned(n)>=minIDs)return dual(core,from,to,flag);
    if(!n){
        writeEmpty(core,to);
        return;
    }
    if(emptyOnly||publishing)return Both(base+0x2359c0)(core,from,to,1);
    if constexpr(LegacyProbe)if(sample&&ant::select(meter.tinySeed,63))return timeTiny(core,from,to,n,(meter.tinySeed&64u)!=0);
    if(!tinyLists(core,from,to,n))Both(base+0x2359c0)(core,from,to,1);
}
static void tinyDual(u8* core,const u8* from,const u8* to,u8 flag){
    runTiny<true>(core,from,to,flag);
}

// 0.9.7. The empty-only policy does not need the alternate classifier's
// registers, scratch or RNG for normal nonempty inputs. Keep its common
// empty completion identical in measured and unmeasured dispatch.
static __attribute__((noinline,noclone)) void empty089(u8* core,const u8* to){
    writeEmpty(core,to);
}
static __attribute__((noinline)) void remaining089(u8* c,const u8* a,const u8* b,u8 flag){
    dual(c,a,b,flag);
}
static void only089(u8* c,const u8* a,const u8* b,u8 flag){
    const auto n=get<u32>(c,0x820);
    if(flag!=1||n>3u)return remaining089(c,a,b,flag);
    if(n)return Both(base+0x2359c0)(c,a,b,1);
    empty089(c,b);
}
