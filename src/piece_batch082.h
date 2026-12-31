#pragma once
// Optional timing of the enclosing piece list. The palette has already been
// uploaded, the object state is not inspected. Preserve the six arguments
// and call the unmodified list owner once, including empty/filtered passes.
namespace pieceBatch {
using List=void(*)(ptr,ptr,u32,ptr,ptr,u8);
#include "list083.h"
#include "draw_route090.h"
struct View { u64 calls,main,mode2,mode3,n,ticks,peak; };
struct Record { View view[2]; u64 stamp,groups; u32 random; bool inside; };
static thread_local Record data{};
static void flush(Record& r){
    auto now=GetTickCount64();
    if(now-r.stamp<5000)return;
    DWORD saved=GetLastError();unsigned csr=_mm_getcsr();
    LARGE_INTEGER hz;
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        ProbeLog log;
        for(int i=0;i<2;++i){
            auto& v=r.view[i];if(!v.calls)continue;
            char line[480];
            snprintf(line,sizeof line,"PIECE_BATCH tid=%lu up=%llu span=%llu hz=%llu route=%d calls=%llu main=%llu m2=%llu m3=%llu n=%llu ticks=%llu peak=%llu",
                GetCurrentThreadId(),now,now-r.stamp,u64(hz.QuadPart),i,v.calls,v.main,v.mode2,v.mode3,v.n,v.ticks,v.peak);
            log.line(line);
            v={};
        }
        if(pass83::enabled){pass83::report(log,pass83::extra,now,u64(hz.QuadPart));pass83::bridge85::report(log,now);}
        if(routeProbe90)trace90::report(log,now,u64(hz.QuadPart));
        r.stamp=now;r.groups=0;
    }
    _mm_setcsr(csr);SetLastError(saved);
}
template<int Route>static void list(ptr a,ptr b,u32 m,ptr s,ptr p,u8 f){
    auto fn=List(base+0x1103da0);
    palette081::Receipt90 receipt{};
    if constexpr(!Route)if(routeProbe90){
        auto& x=palette081::receipt90;
        receipt=x;x={};
    }
    auto& r=data;
    if(r.inside)return fn(a,b,m,s,p,f);
    if(!r.stamp){r.stamp=GetTickCount64();r.random=(0x97abc451u^GetCurrentThreadId())|1u;}
    else if(r.groups&&!(r.groups&255u))flush(r);
    auto& v=r.view[Route];++r.groups;++v.calls;
    v.main+=palette081::watch.main;v.mode2+=m==2;v.mode3+=m==3;
    auto& g=r.random;g^=g<<13;g^=g>>17;g^=g<<5;
    bool batch=pass83::enabled&&pass83::eligible<true>(m);
    const bool deep=batch&&(g&2047u)==1;
    if((g&127u)&&!deep){
        if(batch)return pass83::execute<false>((u8*)a,(u8*)b,m,(u8*)s,(u8*)p,f,nullptr);
        return fn(a,b,m,s,p,f);
    }
    r.inside=true;
    struct Guard {bool& x;~Guard(){x=false;}} guard{r.inside};
    if(deep){
        auto& d=pass83::extra.bins[Route][m].stage;
        if constexpr(!Route)if(routeProbe90){
            auto count=receipt.sk==uintptr_t(s)&&receipt.ctx==uintptr_t(b)&&receipt.poses==uintptr_t(p)?receipt.n:0;
            return trace90::sample(__builtin_return_address(0),count,(u8*)a,(u8*)b,m,(u8*)s,(u8*)p,f,d);
        }
        return pass83::execute<true>((u8*)a,(u8*)b,m,(u8*)s,(u8*)p,f,&d);
    }
    const bool arm=batch&&(g&128u)!=0;
    const auto start=palette081::clock();
    if(arm)pass83::execute<false>((u8*)a,(u8*)b,m,(u8*)s,(u8*)p,f,nullptr);
    else fn(a,b,m,s,p,f);
    const auto elapsed=palette081::clock()-start;
    if(batch){auto& q=pass83::extra.bins[Route][m].arm[arm];++q.n;q.ticks+=elapsed;}
    ++v.n;v.ticks+=elapsed;if(elapsed>v.peak)v.peak=elapsed;
}
static bool valid(){
    // The palette sites immediately preceding both gates can be redirected
    // by this plugin. The 71-byte callee prefix is outside PieceTranspose.
    return crowd::sig(0x1104136,52,0xef7f4a92)&&crowd::sig(0x1102f33,47,0x48425f06)&&
           crowd::sig(0x1103da0,71,0x7084f73e);
}
static bool configure(bool watch,bool want){
    if(!want||!valid()||!pass83::valid())return false;
    Edit points[]={{0x1104165,5,watch?(ptr)list<0>:(ptr)pass83::run},
                   {0x1102f4d,5,watch?(ptr)list<1>:(ptr)pass83::run}};
    pass83::enabled=commitEdits(points,2,[]{return valid()&&pass83::valid();});
    if(watch&&pass83::enabled)trace90::identify((ptr)list<0>);
    return pass83::enabled;
}
static bool install(){
    if(!valid())return false;
    Edit points[]={{0x1104165,5,(ptr)list<0>},{0x1102f4d,5,(ptr)list<1>}};
    return commitEdits(points,2,valid);
}
}
