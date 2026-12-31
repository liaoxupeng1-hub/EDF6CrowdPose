#pragma once
// Included inside ranges. A sampled queue only. No actor address, worker
// handle or callback is retained. Native join still decides completion.
namespace meter {
enum class Policy:u8 { normal,old,share };
static thread_local Policy policy{};
static bool enabled=false;
static std::atomic_flag held=ATOMIC_FLAG_INIT;
struct alignas(64) Slot { std::atomic<DWORD> id{};std::atomic<u32> records{}; };
static Slot slots[24]{};
static __attribute__((noinline)) void tally(int n){
    auto id=GetCurrentThreadId();
    for(auto& s:slots){
        auto other=s.id.load(std::memory_order_relaxed);
        if(!other&&s.id.compare_exchange_strong(other,id,std::memory_order_relaxed))other=id;
        if(other==id){s.records.fetch_add(u32(n),std::memory_order_relaxed);return;}
    }
}
struct Count {u64 batches,records,caller,worker,contributors,maxWorker,peakRecords,missed;};
struct Time {u64 batches,records,ticks,join;};
struct Stats {Count c,large;Time bin[4][2];u32 rng;};
static thread_local Stats stats{};
static inline Count& counts(u64 n){return n<512?stats.c:stats.large;}
static inline bool applies(int n,int threads){
    return pairs&&threads==15&&n>=256&&n<512;
}
static inline bool observable(int n,u64 threads){
    return enabled&&threads==15&&n>=256&&n<=1048576;
}
static inline Policy choose(int n,int threads){
    if(!observable(n,threads))return Policy::normal;
    auto& seed=stats.rng;
    if(!seed)seed=GetCurrentThreadId()^0xa1e57835u;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    if(!(seed&63u)&&!held.test_and_set(std::memory_order_acquire))return Policy::share;
    return applies(n,threads)&&(seed&7u)==1?Policy::old:Policy::normal;
}
static void complete(u64 n,Policy p,u64 elapsed,u64 wait,bool ok){
    if(p!=Policy::share){
        if(!ok||!pairs||n<256||n>=512)return;
        auto& t=stats.bin[(n-256)/64][p!=Policy::old];
        ++t.batches;t.records+=n;t.ticks+=elapsed;t.join+=wait;
        return;
    }
    auto& v=counts(n);
    unsigned active=0,caller=0,worker=0,peak=0;
    auto tid=GetCurrentThreadId();
    for(auto& s:slots){
        auto id=s.id.exchange(0,std::memory_order_relaxed);
        auto count=s.records.exchange(0,std::memory_order_relaxed);
        if(!count)continue;
        if(count>peak)peak=count;
        if(id==tid)caller+=count;
        else{++active;worker+=count;}
    }
    held.clear(std::memory_order_release);
    if(!ok||u64(worker)+caller!=n){++v.missed;return;}
    ++v.batches;v.records+=n;v.caller+=caller;v.worker+=worker;v.contributors+=active;
    if(active>v.maxWorker)v.maxWorker=active;
    v.peakRecords+=peak;
}
static void output(ProbeLog& log,u64 now,u64 hz){
    char buf[384];
    for(int i=0;i<2;++i){
        auto& c=i?stats.large:stats.c;
        if(!c.batches&&!c.missed)continue;
        snprintf(buf,sizeof buf,"%s tid=%lu up=%llu batches=%llu records=%llu caller=%llu worker=%llu contributors=%llu max_worker=%llu peak_records=%llu missed=%llu",
            i?"ANIM_LARGE":"ANIM_SHARE",GetCurrentThreadId(),now,c.batches,c.records,c.caller,c.worker,c.contributors,c.maxWorker,c.peakRecords,c.missed);
        log.line(buf);c={};
    }
    if(!pairs)return;
    for(int b=0;b<4;++b)for(int p=0;p<2;++p){
        auto& v=stats.bin[b][p];if(!v.batches)continue;
        snprintf(buf,sizeof buf,"ANIM_ROUTE tid=%lu up=%llu hz=%llu min_n=%d paired=%d batches=%llu records=%llu ticks=%llu join=%llu",
            GetCurrentThreadId(),now,hz,256+64*b,p,v.batches,v.records,v.ticks,v.join);
        log.line(buf);v={};
    }
}
}
