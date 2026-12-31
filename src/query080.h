#pragma once
// Three projectile producers only. Never replace the shared world query,
// replay a callback, or recycle a result. Samples include in-query collectors.
namespace projectileWatch {
constexpr u32 sites[]={0x234334,0x234982,0x234b98};
constexpr Check spans[]={{0x2342e8,81,0xdc7f65a8},{0x23493b,76,0xfa24dab7},
                         {0x234b4e,79,0x9ef5b7c1},{0x11a70b0,976,0x721815e5}};
struct Totals {u64 calls,n,empty,ids,ticks,peak;};
struct Window {u64 at;unsigned seed;bool busy;Totals phase[3];shotProfile::Bin bins[3][6];};
static thread_local Window data{};
static bool compatible(){
    for(auto s:spans)if(!crowd::sig(s.r,s.n,s.h))return false;
    return true;
}
static __attribute__((noinline)) void finish(Window& w,u64 up){
    LARGE_INTEGER hz;
    if(!QueryPerformanceFrequency(&hz)||hz.QuadPart<=0)return;
    char line[320];ProbeLog log;
    for(unsigned k=0;k<3;++k){
        auto& v=w.phase[k];if(!v.calls)continue;
        std::snprintf(line,sizeof line,"SHOT_QUERY tid=%lu up=%llu span=%llu site=%u calls=%llu n=%llu empty=%llu ids=%llu ticks=%llu peak=%llu hz=%llu",
            GetCurrentThreadId(),up,up-w.at,k,v.calls,v.n,v.empty,v.ids,v.ticks,v.peak,u64(hz.QuadPart));
        log.line(line);v={};
        for(unsigned j=0;j<6;j++){
            auto& r=w.bins[k][j];shotProfile::report(log,r,k,j,up,u64(hz.QuadPart));r={};
        }
    }
    w.at=up;
}
template<unsigned I>static void trace(u8* c,u8* world,u8* a,u8* b,u8* extent){
    auto run=gather::Box(base+0x11a70b0);
    auto& w=data;
    if(w.busy)return run(c,world,a,b,extent);
    w.busy=true;
    if(!w.seed){w.seed=GetCurrentThreadId()^0x9fd1a2cd;w.at=GetTickCount64();}
    auto& v=w.phase[I];++v.calls;
    w.seed^=w.seed<<13;w.seed^=w.seed>>17;w.seed^=w.seed<<5;
    if(!(w.seed&127u)){
        shotProfile::Capture ticket{};
        u64 delta;
        bool detail=shotProfile::enabled&&(w.seed&384u)==0;
        if(!detail&&shotProfile::routes){
            ticket.receiver=c;
            ticket.control=(w.seed&512u)==0;
        }
        if(detail||ticket.receiver){
            shotProfile::Trace guard(ticket);
            const u64 t=ant::clockTicks();run(c,world,a,b,extent);
            delta=ant::clockTicks()-t;
        }else{
            const u64 t=ant::clockTicks();run(c,world,a,b,extent);
            delta=ant::clockTicks()-t;
        }
        ++v.n;v.ticks+=delta;
        if(delta>v.peak)v.peak=delta;
        u32 count=get<u32>(c,32);v.ids+=count;v.empty+=count==0;
        const auto bin=count<=3?count:count<16?4:5;
        shotProfile::add(w.bins[I][bin],ticket,detail,delta,count);
    }else run(c,world,a,b,extent);
    if((v.calls&255u)==0){
        auto up=GetTickCount64();
        if(up-w.at>=5000){
            auto csr=_mm_getcsr();auto err=GetLastError();finish(w,up);SetLastError(err);_mm_setcsr(csr);
        }
    }
    w.busy=false;
}
static bool install(){
    if(!compatible())return false;
    Edit list[]={{sites[0],5,(ptr)trace<0>},{sites[1],5,(ptr)trace<1>},{sites[2],5,(ptr)trace<2>}};
    return commitEdits(list,3,compatible);
}
}
