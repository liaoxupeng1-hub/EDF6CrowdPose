#pragma once
// Test profile only. Does not patch a new site. All timing arms consume
// ONE actual invocation, including any fallback and the empty trajectory.
namespace shortProbe {
static bool enabled=false;
struct Time {u64 n,ticks,direct;};
struct Rows {
    Time all[3],shortage[3],pair[2];
    u64 reason[9],hist[9],fitNoGrowth,growth,moved,outL,outR;
};
struct Meter {u32 seed;u64 at;Rows rows[2][4];bool busy;};
static thread_local Meter local{};
static __attribute__((noinline)) void flush(Meter& m,u64 stamp){
    const auto saved=GetLastError();const auto csr=_mm_getcsr();LARGE_INTEGER hz;
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        ProbeLog log;char line[720];auto tid=GetCurrentThreadId();
        for(int site=0;site<2;site++)for(int n=0;n<=3;n++){
            auto& r=m.rows[site][n];const auto& t=r.all;
            if(!t[0].n&&!t[1].n&&!t[2].n)continue;
            snprintf(line,sizeof line,"TINY_PATH tid=%lu up=%llu span=%llu hz=%llu site=%d n=%d legacy=%llu,%llu current=%llu,%llu,%llu trial=%llu,%llu,%llu",
                tid,stamp,stamp-m.at,u64(hz.QuadPart),site+1,n,t[0].n,t[0].ticks,t[1].n,t[1].ticks,t[1].direct,
                t[2].n,t[2].ticks,t[2].direct);
            log.line(line);
            if(n==2&&pairRoom){
                const auto& left=r.pair[0];const auto& right=r.pair[1];
                if(left.n||right.n){
                    snprintf(line,sizeof line,"PAIR_ROOM tid=%lu up=%llu span=%llu hz=%llu site=%d old=%llu old_ticks=%llu fast=%llu fast_ticks=%llu direct=%llu",
                      tid,stamp,stamp-m.at,u64(hz.QuadPart),site+1,left.n,left.ticks,right.n,right.ticks,right.direct);
                    log.line(line);
                }
            }
            if(n){
                const auto& b=r.shortage;auto a=r.reason;auto h=r.hist;
                snprintf(line,sizeof line,"TINY_ROOM tid=%lu up=%llu site=%d n=%d room=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu short_old=%llu,%llu short_cur=%llu,%llu short_try=%llu,%llu,%llu fit=%llu grew=%llu moved=%llu outL=%llu outR=%llu reason=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu",
                    tid,stamp,site+1,n,h[0],h[1],h[2],h[3],h[4],h[5],h[6],h[7],h[8],
                    b[0].n,b[0].ticks,b[1].n,b[1].ticks,b[2].n,b[2].ticks,b[2].direct,r.fitNoGrowth,r.growth,r.moved,
                    r.outL,r.outR,a[0],a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8]);
                log.line(line);
            }
        }
        memset(m.rows,0,sizeof m.rows);m.at=stamp;
    }
    _mm_setcsr(csr);SetLastError(saved);
}
using Measured=Path(*)(u8*,const u8*,const u8*,u8);
template<int Mode>
static __attribute__((noinline, noclone)) Path run(u8* c,const u8* a,const u8* b,u8 flag){
    if constexpr(Mode==0){
        dual(c,a,b,flag);return Path::other;
    }
    const int n=get<int>(c,0x820);
    if(flag!=1||unsigned(n)>3||!n||publishing){
        runTiny<false>(c,a,b,flag);
        return !n?Path::empty:Path::other;
    }
    Path result;
    if constexpr(Mode==2)result=pairRoom?tinyClassify<true>(c,a,b,2):tinyClassify<true>(c,a,b,n);
    else result=tinyClassify<false>(c,a,b,n);
    if(result!=Path::direct)Both(base+0x2359c0)(c,a,b,flag);
    return result;
}
static __attribute__((noinline)) void observe(Meter& m,unsigned site,u8* c,const u8* a,const u8* b,u8 flag,int n){
    m.busy=true;
    struct Done{Meter& m;~Done(){m.busy=false;}} done{m};
    const auto beforeL=get<IDs>(c,0x8c8),beforeR=get<IDs>(c,0x8d8);
    const int l=capacity(beforeL),r=capacity(beforeR);
    const bool gap=l<n||r<n;
    const unsigned pick=(m.seed>>7)&3;
    // Restrict the final-length trial to 2 entries with a real initial gap.
    // When enabled, compare only the intended asymmetric case against
    // 085. Other initial shortages take 085 or the native arm, never trial.
    const bool paired=pairRoom&&n==2&&l>=2&&r<2;
    const unsigned which=paired?1u+(pick&1u):
        (!pairRoom&&n==2&&gap?(pick==2?2u:(pick&1u)):(pick&1u));
    static constexpr Measured methods[]={run<0>,run<1>,run<2>};
    auto fn=methods[which];
    const auto t=ant::clockTicks();
    Path result=fn(c,a,b,flag);
    const auto ticks=ant::clockTicks()-t;
    auto& row=m.rows[site][n];
    const bool accepted=result==Path::direct||result==Path::empty;
    auto store=[&](Time& q){++q.n;q.ticks+=ticks;q.direct+=accepted;};
    store(row.all[which]);
    if(paired)store(row.pair[which-1]);
    if(n){
        if(which)++row.reason[unsigned(result)];
        ++row.hist[(l>1?2:l)*3+(r>1?2:r)];
        auto x=get<IDs>(c,0x8c8),y=get<IDs>(c,0x8d8);
        if(x.size>=0&&y.size>=0){row.outL+=x.size;row.outR+=y.size;}
        if(gap){
            store(row.shortage[which]);
            bool grew=capacity(x)>l||capacity(y)>r;
            bool moved=beforeL.p!=x.p||beforeR.p!=y.p;
            row.growth+=grew;row.moved+=moved;
            row.fitNoGrowth+=!grew&&!moved&&x.size>=0&&y.size>=0&&x.size<=l&&y.size<=r;
        }
    }
    const auto now=GetTickCount64();
    if(!m.at)m.at=now;
    else if(now-m.at>=5000)flush(m,now);
}
template<unsigned Site>
static void capture(u8* c,const u8* a,const u8* b,u8 flag){
    const int n=get<int>(c,0x820);
    if(flag!=1||unsigned(n)>3)return dual(c,a,b,flag);
    if(n&&emptyOnly)return Both(base+0x2359c0)(c,a,b,1);
    auto& m=local;
    if(!m.busy&&!publishing&&ant::select(m.seed,127))
        return observe(m,Site,c,a,b,flag,n);
    runTiny<false>(c,a,b,flag);
}

// The sample is already known to be empty. Compare the native post-cast
// routine directly with the same completion used by the normal path.
// Do not time a classifier with a different cold entry for each arm.
static __attribute__((noinline)) void sampleEmpty089(Meter& m,unsigned site,u8* c,const u8* a,const u8* b){
    m.busy=true;
    struct Done{Meter& m;~Done(){m.busy=false;}} done{m};
    const unsigned which=(m.seed>>7)&1u;
    const auto t=ant::clockTicks();
    if(which)empty089(c,b);
    else Both(base+0x2359c0)(c,a,b,1);
    const auto dt=ant::clockTicks()-t;
    auto& v=m.rows[site][0].all[which];
    ++v.n;v.ticks+=dt;v.direct+=which;
    const auto now=GetTickCount64();
    if(!m.at)m.at=now;
    else if(now-m.at>=5000)flush(m,now);
}
template<unsigned Site>
static void only089(u8* c,const u8* a,const u8* b,u8 flag){
    const auto n=get<u32>(c,0x820);
    if(flag!=1||n>3u)return remaining089(c,a,b,flag);
    if(n)return Both(base+0x2359c0)(c,a,b,1);
    auto& m=local;
    if(!m.busy&&!publishing&&ant::select(m.seed,127))
        return sampleEmpty089(m,Site,c,a,b);
    empty089(c,b);
}
}
