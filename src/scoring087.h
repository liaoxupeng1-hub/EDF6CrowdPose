#pragma once
// Inside targets. The 0.8.6 constructor, walk validation and lock remain the
// only entry. Never infer that a target is valid from a previous traversal.
namespace score87 {
static bool optimize=false,probe=false;
enum Result : unsigned { built,hit,empty,small,large,multi,invalid,tree,source,changed,other,results };
static inline bool live(ptr callback=base+bridge88::stock){
    // Full checksums are checked at installation. Also reject redirected
    // visitor, lock or walk entries and both callback dispatch paths.
    return get<ptr>(base,bridge88::slot)==callback&&bridge88::accept(callback,false)&&get<ptr>(base,0x17d7210)==base+0x5e2cc0&&
           get<ptr>(base,0x17d7208)==base+0x5e07d0&&
           get<u64>(base,0x54a3b0)==0x83485708245c8948ULL&&
           get<u64>(base,0x54a3ba)==0xfffd0000039c82f7ULL&&
           get<u64>(base,0x54a45e)==0x00000548888b4828ULL&&
           get<u64>(base,0x54a481)==0xc62f0f2043100ff3ULL&&
           get<u64>(base,0x5e0f20)==0x6c894810245c8948ULL&&
           get<u64>(base,0x5e2cc0)==0x48018b4808498b48ULL&&
           get<u64>(base,0x5e07d0)==0x8d4820ec83485340ULL&&
           get<u64>(base,0x50bc0)==0x8b4820ec83485340ULL&&
           get<u64>(base,0x50be0)==0x8b4820ec83485340ULL;
}
// Eligibility bits 0 and 2 are the only admitted values. Match the game's
// four-lane subtraction, overwrite W before its square, then (yy+xx)+zz,
// correctly rounded sqrt, optional weight and strict first-wins comparison.
// Use ordered scalar instructions and retain the normally unused fourth
// lane, including all masked arithmetic status effects.
static inline void consider(u8* task,u8* candidate){
    if(get<u32>(candidate,0x39c)&~2u)return;
    auto pos=_mm_loadu_ps(reinterpret_cast<const float*>(candidate+0x90));
    auto d=pos;
    asm volatile("subps %2,%0\n\tblendps $8,%1,%0\n\tmulps %0,%0"
                 :"+&x"(d):"x"(pos),"x"(_mm_loadu_ps(reinterpret_cast<const float*>(task+16))));
    auto sum=_mm_add_ss(_mm_add_ss(_mm_shuffle_ps(d,d,0x55),d),_mm_shuffle_ps(d,d,0xaa));
    auto dist=_mm_sqrt_ss(sum);
    if(task[0x38])dist=_mm_mul_ss(dist,_mm_load_ss(reinterpret_cast<const float*>(candidate+0x47c)));
    auto best=reinterpret_cast<float*>(task+0x20);
    if(_mm_comigt_ss(_mm_load_ss(best),dist)){
        _mm_store_ss(best,dist);
        memcpy(task+0x30,&candidate,sizeof candidate);
    }
}
static inline unsigned family(u8* self){
    if(!self)return 12;
    switch(get<uintptr_t>(self,0)-uintptr_t(base)){
        case 0x17bb798:return 0;case 0x17bc648:return 1;
        case 0x17be120:return 2;case 0x17be7e0:return 3;
        case 0x17bcee0:return 4;case 0x17bd638:return 5;
        case 0x17bdac0:return 6;case 0x17afee0:return 7;
        case 0x17cc2a8:case 0x17cc838:return 8;
        case 0x17aa648:return 9;
        case 0x17ab4b0:case 0x17ab118:case 0x17ab770:return 10;
        case 0x17ac4b8:case 0x17ada78:case 0x17ae088:case 0x17ae968:
        case 0x17aed50:case 0x17af200:case 0x17af9f8:return 11;
        default:return 12;
    }
}
struct Observation {
    u64 start=0,lock=0,index=0,visit=0;
    u32 size=0;unsigned kind=12;
    team90::Ticket teams{};
    bool timed=false,fast=false,controlTiny=false;
};
struct Time {u64 n,ticks,lock,index,visit,nodes;};
struct Class {u64 calls,walks,nodes,peak,cur;u32 peakStep;};
struct Totals {
    Class groups[13];
    Time arms[3][5];
    struct Small {u64 built,hit,fast,nodes;} tiny;
    u64 cooperating,direct,routed,rejected;
    u64 reasons[results],count,nodes,fast,out,steps,peak,gaps;
    u32 first,last,peakStep,hist[1025];
};
struct State {Totals sum;u64 stamp;u32 rng;};
static thread_local State state{};
static inline void record(Result result,const Observation& q){
    // The small fallback and active arm both time the complete acquisition,
    // traversal and release. Keep clock reads and timed accounting identical.
    const u64 teamElapsed=(q.teams.route!=team90::none&&q.timed)?ant::clockTicks()-q.start:0;
    const bool timedSmall=q.timed&&(q.controlTiny||((result==built||result==hit)&&q.size<minSize));
    const u64 endSmall=timedSmall?ant::clockTicks():0;
    auto& t=state.sum;auto& c=t.groups[q.kind];
    ++c.cur;++c.calls;++t.count;++t.reasons[result];
    if(q.teams.route!=team90::none){
        team90::record(q.teams,q.kind,teamElapsed,q.timed);
        return;
    }
    const bool valid=result==hit||result==built;
    if(valid){++c.walks;c.nodes+=q.size;t.nodes+=q.size;t.fast+=q.fast;}
    const bool tiny=valid&&q.size<minSize;
    if(tiny){
        (result==hit?t.tiny.hit:t.tiny.built)++;
        t.tiny.fast+=q.fast;t.tiny.nodes+=q.size;
    }
    if(!q.timed)return;
    auto& a=t.arms[valid?int(q.fast):2][tiny||q.controlTiny?4:!valid?3:q.size<128?0:q.size<512?1:2];
    ++a.n;a.ticks+=(timedSmall?endSmall:ant::clockTicks())-q.start;
    a.lock+=q.lock;a.index+=q.index;a.visit+=q.visit;
    if(valid||q.controlTiny)a.nodes+=q.size;
}
static unsigned quantile(const Totals& t,unsigned percent){
    const auto n=(t.steps*percent+99)/100;u64 j=0;
    for(unsigned i=0;i<1024;i++){j+=t.hist[i];if(j>=n)return i;}
    return 1024;
}
static __attribute__((noinline)) void flush(State& s,u64 now){
    DWORD error=GetLastError();unsigned csr=_mm_getcsr();
    LARGE_INTEGER hz;
    if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
        auto& t=s.sum;char line[768];const auto id=GetCurrentThreadId();
        ProbeLog log;const auto span=now-s.stamp;
        auto a=t.reasons;
        snprintf(line,sizeof line,"TARGET_SCORE tid=%lu up=%llu span=%llu hz=%llu steps=%llu first=%lu last=%lu gaps=%llu peak=%llu peak_step=%lu p95=%u p99=%u over=%lu calls=%llu built=%llu hit=%llu fast=%llu nodes=%llu empty=%llu small=%llu large=%llu multi=%llu invalid=%llu tree=%llu source=%llu changed=%llu other=%llu out=%llu",
            id,now,span,u64(hz.QuadPart),t.steps,t.first,t.last,t.gaps,t.peak,t.peakStep,quantile(t,95),quantile(t,99),t.hist[1024],t.count,
            a[built],a[hit],t.fast,t.nodes,a[empty],a[small],a[large],a[multi],a[invalid],a[tree],a[source],a[changed],a[other],t.out);
        log.line(line);
        if(bridge88::enabled||t.rejected){
            snprintf(line,sizeof line,"TARGET_BRIDGE tid=%lu up=%llu span=%llu hz=%llu walks=%llu direct=%llu routed=%llu rejected=%llu",
                id,now,span,u64(hz.QuadPart),t.cooperating,t.direct,t.routed,t.rejected);
            log.line(line);
        }
        if(team90::enabled)team90::flush(log,id,now,span,u64(hz.QuadPart));
        if(small89){
            auto& r=t.tiny;
            snprintf(line,sizeof line,"TARGET_SMALL tid=%lu up=%llu span=%llu hz=%llu walks=%llu built=%llu hit=%llu fast=%llu nodes=%llu sampled_old=%llu sampled_new=%llu",
                id,now,span,u64(hz.QuadPart),r.built+r.hit,r.built,r.hit,r.fast,r.nodes,t.arms[2][4].n,t.arms[1][4].n);
            log.line(line);
        }
        for(int arm=0;arm<3;++arm)for(int band=0;band<5;++band){
            auto& r=t.arms[arm][band];if(!r.n)continue;
            snprintf(line,sizeof line,"TARGET_ARM tid=%lu up=%llu span=%llu hz=%llu arm=%d band=%d n=%llu ticks=%llu lock=%llu index=%llu visit=%llu nodes=%llu",
                id,now,span,u64(hz.QuadPart),arm,band,r.n,r.ticks,r.lock,r.index,r.visit,r.nodes);
            log.line(line);
        }
        for(int k=0;k<13;++k){
            auto& c=t.groups[k];if(!c.calls)continue;
            snprintf(line,sizeof line,"TARGET_CLASS tid=%lu up=%llu span=%llu hz=%llu family=%d calls=%llu walks=%llu nodes=%llu peak=%llu peak_step=%lu",
                id,now,span,u64(hz.QuadPart),k,c.calls,c.walks,c.nodes,c.peak,c.peakStep);
            log.line(line);
        }
        s.sum={};s.stamp=now;
    }
    _mm_setcsr(csr);SetLastError(error);
}
static void closeStep(u32 step){
    auto& s=state;auto& t=s.sum;
    if(!t.steps){t.first=step;t.peakStep=step;}
    else t.gaps+=step!=t.last+1;
    ++t.steps;t.last=step;
    u64 n=0;
    for(auto& c:t.groups){
        n+=c.cur;
        if(c.cur>c.peak){c.peak=c.cur;c.peakStep=step;}
        c.cur=0;
    }
    ++t.hist[n<1024?n:1024];
    if(n>t.peak){t.peak=n;t.peakStep=step;}
    const u64 now=GetTickCount64();
    if(now-s.stamp>=5000)flush(s,now);
}
}
