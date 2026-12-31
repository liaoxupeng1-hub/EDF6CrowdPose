#pragma once
// Included in frame94. Narrow scope: the main frame's command fence only.
// The optional event arm is off by default. It leaves the engine's immediate
// test, Sleep(0), timeout loop, message pump and cleanup in place.
namespace sync97 {
constexpr u32 timerCall=0x111ccbf,retryCall=0x111cd49,resetCall=0x111cd5c,cleanupCall=0x111cd7c;
static bool active=false,timing=false,park=false;
static u64 threshold,ceiling;
struct Ticket {
    uintptr_t identity;
    u64 start,stop,release;
    u64 checks,timed,success,expired,errors;
    bool invalid,late,clean;
};
static thread_local Ticket* current=nullptr;
struct Scope {
    Ticket* prior;
    explicit Scope(Ticket* t):prior(current){current=prior?nullptr:t;}
    ~Scope(){current=prior;}
};
struct Sample{
    u64 n,missing,setup,poll,release,rest,unresolved,maxPoll,maxRelease;
    u64 checks,timed,success,expired,errors;
    void add(const Ticket& t,u64 begin,u64 end){
        if(!timing)return;
        checks+=t.checks;timed+=t.timed;success+=t.success;expired+=t.expired;errors+=t.errors;
        if(t.invalid||!t.clean||!t.identity||t.start<begin||t.stop<t.start||end<t.stop||t.release>end-t.stop){
            ++missing;unresolved+=end-begin;return;
        }
        const u64 wait=t.stop-t.start;
        ++n;setup+=t.start-begin;poll+=wait;release+=t.release;rest+=end-t.stop-t.release;
        if(wait>maxPoll)maxPoll=wait;
        if(t.release>maxRelease)maxRelease=t.release;
    }
    void print(ProbeLog& log,u64 up,const char* label)const{
        if(!timing||(!n&&!missing))return;
        char line[640];
        snprintf(line,sizeof line,"%s tid=%lu up=%llu n=%llu unknown=%llu setup=%llu poll=%llu release=%llu rest=%llu unresolved=%llu maxPoll=%llu maxRelease=%llu retries=%llu timed=%llu success=%llu expired=%llu errors=%llu",
            label,GetCurrentThreadId(),up,n,missing,setup,poll,release,rest,unresolved,maxPoll,maxRelease,checks,timed,success,expired,errors);
        log.line(line);
    }
};
}
