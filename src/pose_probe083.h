#pragma once
// Included inside enemyPose. Timing only after the actor's parent layout
// has passed preflight. Select one implementation, never run a second solve.
namespace rowsProbe {
struct Timed {u64 n,ticks,rows;};
struct Band {u64 calls;Timed arm[2];};
struct Stats {Band bands[4];u64 last;unsigned seed;};
static bool enabled=false;
static thread_local Stats data{};
static __attribute__((noinline)) void flush(Stats& s,u64 now){
    auto status=_mm_getcsr();auto error=GetLastError();
    LARGE_INTEGER hz{};
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        ProbeLog log;
        for(int i=0;i<4;i++){
            auto& g=s.bands[i];if(!g.calls)continue;
            auto a=g.arm[0],b=g.arm[1];char line[432];
            snprintf(line,sizeof line,"POSE_ROWS tid=%lu up=%llu span=%llu hz=%llu band=%d calls=%llu old=%llu old_rows=%llu old_ticks=%llu wide=%llu wide_rows=%llu wide_ticks=%llu",
                GetCurrentThreadId(),now,now-s.last,u64(hz.QuadPart),i,g.calls,a.n,a.rows,a.ticks,b.n,b.rows,b.ticks);
            log.line(line);g={};
        }
        s.last=now;
    }
    SetLastError(error);_mm_setcsr(status);
}
static inline bool selected(int n,Timed*& timer){
    auto& s=data;
    if(!s.last){s.last=GetTickCount64();s.seed=(GetCurrentThreadId()^0x5c7acb34u)|1u;}
    auto& v=s.seed;v^=v<<13;v^=v>>17;v^=v<<5;
    auto& band=s.bands[n<=24?0:n<=48?1:n<=96?2:3];
    if(v&127u){++band.calls;return true;}
    auto now=GetTickCount64();
    if(now-s.last>=5000)flush(s,now);
    ++band.calls;
    int wide=(v>>7)&1;
    timer=band.arm+wide;
    return wide!=0;
}
}
