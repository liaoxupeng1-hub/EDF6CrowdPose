#pragma once
// All sites below exist in the original game code. None edits a shared D3D
// vtable or changes material selection, device state or group order.
namespace piece082 {
static bool uploadsOK(){
    return crowd::sig(0x113f860,48,0x13aa0dc3)&&crowd::sig(0x113d240,14,0x57245180);
}
static bool routeOK(){
    return uploadsOK()&&crowd::sig(0x11009a0,495,0x2e9ec7f5)&&
           crowd::sig(0x6c2c10,143,0x7d94f80a)&&crowd::sig(0x1102ed0,146,0x59e862bc);
}
static bool routes(){
    if(!routeOK())return false;
    Edit sites[]={{0x6c2c8a,5,(ptr)drawRoute<1>},{0x1102f2e,5,(ptr)drawRoute<2>}};
    return commitEdits(sites,2,routeOK);
}
static bool ok(){
    return support()&&uploadsOK()&&crowd::sig(0x1103da0,634,0xace30ea1)&&
           crowd::sig(transpose,sizeof code,0x47d4a508)&&crowd::sig(0x1103f78,5,0x08757087);
}
// Measurements from the two child operations have separate samples.
// issue includes the material selector. A selected pass need not draw.
using Piece=void(*)(u8*,u8*,u32,u8,ptr);
using Select=u64(*)(u8*,u8*,u32,u32,u8);
struct Totals {
    u64 at,upload,part,uploadMain,partMain,un,pn,ut,pt,choices,declined,chooseTicks;
    u32 seed;
    bool busy,observe;
};
static thread_local Totals state{};
static std::atomic<unsigned> selecting{};
static inline bool sample(Totals& s){
    if(!s.seed)s.seed=0xaff09abdu^GetCurrentThreadId();
    s.seed^=s.seed<<13;s.seed^=s.seed>>17;s.seed^=s.seed<<5;
    return !(s.seed&127u);
}
static void flush(Totals& s){
    auto now=GetTickCount64();
    if(!s.at){s.at=now;return;}
    if(now-s.at<5000)return;
    const auto saved=GetLastError();auto csr=_mm_getcsr();
    LARGE_INTEGER hz{};
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        char line[640];ProbeLog log;
        snprintf(line,sizeof line,"PIECES tid=%lu up=%llu span=%llu hz=%llu upload=%llu part=%llu uploadMain=%llu partMain=%llu un=%llu pn=%llu ut=%llu pt=%llu choices=%llu declined=%llu choose_ticks=%llu",
           GetCurrentThreadId(),now,now-s.at,u64(hz.QuadPart),s.upload,s.part,s.uploadMain,s.partMain,s.un,s.pn,s.ut,s.pt,s.choices,s.declined,s.chooseTicks);
        log.line(line);
        const u32 rnd=s.seed;s={};s.seed=rnd;s.at=now;
    }
    _mm_setcsr(csr);SetLastError(saved);
}
static void upload(u8* slot,void* ctx,float* matrix){
    auto fn=Upload(base+0x113f860);auto& s=state;
    if(s.busy)return fn(slot,ctx,matrix);
    bool timed=sample(s);++s.upload;s.uploadMain+=palette081::watch.main;
    if(!timed)return fn(slot,ctx,matrix);
    s.busy=true;
    const auto a=palette081::clock();fn(slot,ctx,matrix);
    s.ut+=palette081::clock()-a;++s.un;s.busy=false;
}
static u64 choose(u8* mesh,u8* ctx,u32 mode,u32 phase,u8 flag){
    auto fn=Select(base+0x10ffac0);
    if(!selecting.load(std::memory_order_relaxed))return fn(mesh,ctx,mode,phase,flag);
    auto& s=state;
    if(!s.observe)return fn(mesh,ctx,mode,phase,flag);
    s.observe=false;
    const auto a=palette081::clock();
    auto id=fn(mesh,ctx,mode,phase,flag);
    s.chooseTicks+=palette081::clock()-a;++s.choices;s.declined+=id==~u64(0);
    return id;
}
static void issue(u8* mesh,u8* ctx,u32 mode,u8 flag,ptr cache){
    auto fn=Piece(base+0x10ff4e0);auto& s=state;
    if(s.busy)return fn(mesh,ctx,mode,flag,cache);
    if(!s.at)s.at=GetTickCount64();
    else if(s.part&&!(s.part&1023u))flush(s);
    ++s.part;s.partMain+=palette081::watch.main;
    if(!sample(s))return fn(mesh,ctx,mode,flag,cache);
    s.busy=s.observe=true;
    selecting.fetch_add(1,std::memory_order_relaxed);
    struct End{Totals& t;~End(){t.busy=t.observe=false;selecting.fetch_sub(1,std::memory_order_relaxed);}} guard{s};
    const auto a=palette081::clock();fn(mesh,ctx,mode,flag,cache);
    s.pt+=palette081::clock()-a;++s.pn;
}
static bool meterOK(){
    return crowd::sig(0x10ff4e0,308,0x04fb4ddd)&&crowd::sig(0x10ffac0,96,0x6a1da0ef)&&
           crowd::sig(0x1103fd1,5,0x208b4adc)&&crowd::sig(0x10ff4f7,5,0x79920524);
}
static bool install(bool swap,bool meter){
    auto valid=[=]{return ok()&&(!meter||meterOK());};
    if((!swap&&!meter)||!valid())return false;
    Edit edits[4]{};int n=0;
    if(swap)edits[n++]={transpose,u32(sizeof code),nullptr};
    if(meter){
        edits[n++]={0x1103f78,5,(ptr)upload};
        edits[n++]={0x1103fd1,5,(ptr)issue};
        edits[n++]={0x10ff4f7,5,(ptr)choose};
    }
    return commitEdits(edits,n,valid);
}
static void enable(bool extra,bool fast,bool meter){
    if(extra)logline(routes()?"ACTIVE PaletteRoutes sites=2":"REFUSED PaletteRoutes: signatures");
    if(!fast&&!meter)return;
    if(meter&&!meterOK()){meter=false;logline("REFUSED PieceProbe: material path changed");}
    if(!fast&&!meter)return;
    if(!install(fast,meter)){logline("REFUSED PiecePrep: version, conflict or rollback");return;}
    if(fast)logline("ACTIVE PieceTranspose rigid");
    if(meter)logline("ACTIVE PieceProbe sample=1/128");
}
}
