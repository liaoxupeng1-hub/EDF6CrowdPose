#pragma once
// Only the mode-zero producer calls setProperties here. Shadow (mode 1),
// distant (mode 2), initialization, global imports and query policy are not edited.
// The optional timing route never requests an additional query or read.
namespace visibility {
constexpr u32 setSite=0x11b6b14,processSite=0x11b5af9,readSite=0x11e4244,
              pollSite=0x1631860, yieldSite=0x1631829;
constexpr Check mainProof[]={
    {0x11b6aa0,893,0x03ee7639},{0x1198641,26,0x7bc72a22},{0x12d6110,18,0x6839ede0}
};
constexpr Check probeProof[]={
    {0x11b5a70,190,0xce1f48ff},{0x11e1bc0,579,0x635ae61d},
    {0x11b51f0,537,0x70b8a533},{0x11e41f8,118,0x722b9f07},
    {0x1631790,340,0x073aeb3f},{0x12d618e,18,0xadca3315}
};
constexpr Check engineProof[]={
    {0x2b4b8,102,0xe70ebbc3},{0x26997,176,0x572386fa},
    {0x2fd70,144,0x70c4652c},{0x2cf60,80,0xce031831},{0x2cca0,80,0xef9bae89}
};
static bool engine(u8* m){
    if(!m)return false;
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!read(m,&dos,sizeof dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<=0||dos.e_lfanew>4096||
       !read(m+dos.e_lfanew,&nt,sizeof nt)||nt.Signature!=IMAGE_NT_SIGNATURE||
       nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt.FileHeader.TimeDateStamp!=0x678cc67f||
       nt.OptionalHeader.SizeOfImage!=0xc1000)return false;
    for(auto s:engineProof){
        u8 buf[256];if(s.n>sizeof buf||!read(m+s.r,buf,s.n))return false;
        u32 h=2166136261u;
        for(u32 i=0;i<s.n;++i)h=(h^buf[i])*16777619u;
        if(h!=s.h)return false;
    }
    for(auto s:{Check{0x1756868,0x2cf60,0},Check{0x1756870,0x2cca0,0},Check{0x1756888,0x2fd70,0}}){
        u8* target=nullptr;
        if(!imageRange(s.r,8)||!read(base+s.r,&target,8)||target!=m+s.n)return false;
    }
    return true;
}
static bool compatible(u8* module,bool diagnostics){
    if(!engine(module))return false;
    for(auto s:mainProof)if(!crowd::sig(s.r,s.n,s.h))return false;
    if(diagnostics)for(auto s:probeProof)if(!crowd::sig(s.r,s.n,s.h))return false;
    return true;
}
static bool leaf=false,observe=false;
static std::atomic<u64> requested{},applied{};
static inline unsigned selectMask(ptr camera,unsigned native,bool on){
    // Unknown masks, no occlusion and pre-existing extra policies stay native.
    return (on&&camera&&(native==3u||native==11u))?native|4u:native;
}
using SetProps=void(*)(ptr,unsigned);
using Resolve=void(*)(ptr,ptr);
using Result=u8(*)(ptr,ptr,ptr,ptr,u8);
using SleepFn=void(WINAPI*)(DWORD);
static void apply(ptr camera,unsigned native){
    const unsigned mask=selectMask(camera,native,leaf);
    if(observe){
        requested.fetch_add(1,std::memory_order_relaxed);
        if(mask!=native)applied.fetch_add(1,std::memory_order_relaxed);
    }
    SetProps(base+0x12d611c)(camera,mask);
}
static inline u64 now(){
    LARGE_INTEGER q;QueryPerformanceCounter(&q);return u64(q.QuadPart);
}
struct Interval {
    u64 at,views,processTicks,queries,required,polls,late,retries,failed,miss,
        readTicks,requiredTicks,lateTicks,maxRead,yields,yieldTicks;
};
struct Sample {u64 polls; bool late;};
struct Thread {
    Interval stats;
    Sample* current;
    bool main;
    unsigned depth;
};
static thread_local Thread local{};
static void flush(Interval& a,u64 stamp){
    LARGE_INTEGER hz;
    if(!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0)return;
    // Raw integer ticks avoid FP state changes. Only once per ~5s, after
    // processVisibility and outside the reader lock. set/applied are global
    // cumulative values, other counters describe this thread's interval.
    char line[768];
    std::snprintf(line,sizeof line,
      "UMBRA tid=%lu up=%llu span=%llu leaf=%u set=%llu applied=%llu hz=%llu views=%llu value=%llu required=%llu polls=%llu pending=%llu retries=%llu failed=%llu unresolved=%llu process_ticks=%llu read_ticks=%llu required_ticks=%llu pending_ticks=%llu max_ticks=%llu yields=%llu yield_ticks=%llu",
      GetCurrentThreadId(),stamp,stamp-a.at,unsigned(leaf),
      requested.load(std::memory_order_relaxed),applied.load(std::memory_order_relaxed),u64(hz.QuadPart),
      a.views,a.queries,a.required,a.polls,a.late,a.retries,a.failed,a.miss,
      a.processTicks,a.readTicks,a.requiredTicks,a.lateTicks,a.maxRead,a.yields,a.yieldTicks);
    a={};a.at=stamp; ProbeLog log;log.line(line);
}
// The original D3D call and the native retry decision remain paired. No
// QPC, files, synchronization or allocation in the polling loop.
static HRESULT WINAPI getData(ID3D11DeviceContext* dc,ID3D11Asynchronous* query,void* dst,UINT bytes,UINT flags){
    auto* s=local.current;
    HRESULT hr=dc->GetData(query,dst,bytes,flags);
    if(s){
        if(!s->polls)s->late=(hr==S_FALSE);
        ++s->polls;
        if(FAILED(hr))++local.stats.failed;
    }
    return hr;
}
static void WINAPI lockSleep(DWORD duration){
    auto impl=get<SleepFn>(base,0x1755728);
    if(!local.current){impl(duration);return;}
    const u64 t=now();impl(duration);
    local.stats.yieldTicks+=now()-t;++local.stats.yields;
}
static u8 readResult(ptr owner,ptr query,ptr context,ptr data,u8 mustWait){
    auto& q=local;
    if(!q.main||q.current||q.depth!=1)return Result(base+0x1631790)(owner,query,context,data,mustWait);
    Sample s{};q.current=&s;
    const u64 t=now();
    const u8 ready=Result(base+0x1631790)(owner,query,context,data,mustWait);
    const u64 elapsed=now()-t;
    q.current=nullptr;
    auto& a=q.stats;++a.queries;a.polls+=s.polls;a.readTicks+=elapsed;
    if(!ready)++a.miss;
    if(mustWait){++a.required;a.requiredTicks+=elapsed;}
    if(s.polls>1)a.retries+=s.polls-1;
    if(s.late){++a.late;a.lateTicks+=elapsed;}
    if(elapsed>a.maxRead)a.maxRead=elapsed;
    return ready;
}
static void consume(ptr camera,u8* commander){
    auto& q=local;
    // The mode was copied by the preceding native preparation step.
    if(q.depth||!commander||get<u32>(commander,0xe4)!=0){
        auto* prev=q.current;q.current=nullptr;++q.depth;
        const auto outer=palette081::scope(false);
        Resolve(base+0x12d6116)(camera,commander);
        palette081::restore(outer);
        --q.depth;q.current=prev;return;
    }
    auto& a=q.stats;
    if(!a.at)a.at=GetTickCount64();
    ++q.depth;q.main=true;
    const auto outer=palette081::scope(true);
    const u64 t=now();
    Resolve(base+0x12d6116)(camera,commander);
    a.processTicks+=now()-t;++a.views;
    palette081::restore(outer);
    q.main=false;--q.depth;
    auto stamp=GetTickCount64();
    if(stamp-a.at>=5000){
        auto err=GetLastError();auto csr=_mm_getcsr();
        flush(a,stamp);_mm_setcsr(csr);SetLastError(err);
    }
}
// Independent primary-view counter. No D3D poll, yield, or result interception.
static void count94(ptr camera,u8* commander){
    auto& q=local;
    const bool main=!q.depth&&commander&&get<u32>(commander,0xe4)==0;
    const auto outer=palette081::scope(main);
    ++q.depth;
    if(main&&!q.stats.at)q.stats.at=GetTickCount64();
    if(main)watch99::view(true);
    Resolve(base+0x12d6116)(camera,commander);
    --q.depth;palette081::restore(outer);
    if(!main)return;
    watch99::view(false);
    auto& a=q.stats;++a.views;
    const u64 up=GetTickCount64();
    if(up-a.at>=5000){
        const auto e=GetLastError();const auto csr=_mm_getcsr();
        {
            char b[200];ProbeLog log;
            snprintf(b,sizeof b,"VIEW_CLOCK tid=%lu up=%llu span=%llu views=%llu",GetCurrentThreadId(),up,up-a.at,a.views);
            log.line(b);a.at=up;a.views=0;
        }
        _mm_setcsr(csr);SetLastError(e);
    }
}
static bool light94(){
    const auto check=[](){return !observe&&crowd::sig(0x11b5a70,190,0xce1f48ff);};
    Edit item{processSite,5,(ptr)count94};
    return check()&&commitEdits(&item,1,check);
}
static bool install(u8* module,bool on,bool probes){
    if(!on&&!probes)return true;
    auto valid=[&]{return compatible(module,probes);};
    if(!valid())return false;
    leaf=on;observe=probes;
    Edit edits[]={{setSite,5,(ptr)apply},{processSite,5,(ptr)consume},
                  {readSite,5,(ptr)readResult},{pollSite,6,(ptr)getData},{yieldSite,6,(ptr)lockSleep}};
    return commitEdits(edits,probes?5:1,valid);
}
static bool enable(bool on,bool probes){
    if(!on&&!probes)return false;
    auto* module=(u8*)GetModuleHandleW(L"umbra_sandlot.dll");
    if(!module){logline("SKIPPED Umbra module unavailable");return false;}
    if(!install(module,on,probes)){logline("REFUSED Umbra build or conflict");return false;}
    if(probes)logline("ACTIVE UmbraProbe mode=0");
    logline(on?"ACTIVE UmbraLeafOnly main":"UMBRA_POLICY native");
    return true;
}
}

