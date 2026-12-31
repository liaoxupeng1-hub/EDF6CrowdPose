#pragma once
// Included inside impact. Only the original, stack-owned explosion collector.
// Its validated caller initializes the queue empty, repeatedly appends or
// merges one event, then drains it after the loop. Merge changes only parts.
// Never index the shared world, key lifetimes, or the damage result.
static bool areaIndex=false;
namespace area080 {
constexpr u32 threshold=64,slots=4096,limit=slots/2,mask=slots-1;
struct Totals {
    std::atomic<u64> started{},queues{},lookups{},found{},aborted{};
};
static Totals counts{};
static bool telemetry=false; // only AIQueueProbe consumes these totals
static_assert(std::atomic<u64>::is_always_lock_free);
struct Directory {
    // Identities are compared only and never dereferenced. No pointers to
    // targets, owners, weak controls, or damage rows are held by the table.
    uintptr_t stackId,storageId;
    u64 capacity;
    u32 last,covered,epoch;
    u32 slotsByHash[slots]; // high bits = epoch, low bits = first ordinal
    void reset(uintptr_t stack){
        stackId=stack;last=covered=0;
    }
    void reject(){
        stackId=0;
        if(telemetry)counts.aborted.fetch_add(1,std::memory_order_relaxed);
    }
    void clear(){
        covered=0;
        epoch+=slots;
        if(!epoch){
            memset(slotsByHash,0,sizeof slotsByHash);
            epoch=slots;
        }
    }
    static inline u32 bucket(ptr p){
        return u32((uintptr_t(p)*0x9e3779b97f4a7c15ull)>>52);
    }
    // Distinct hash collisions are disambiguated with a full pointer read
    // from this call's own locked queue. Keep the first row even if expired;
    // native code handles the real weak lock and any subsequent matches.
    u32* locate(u8* begin,ptr p){
        u32 i=bucket(p);
        for(unsigned k=0;k<32;k++,i=(i+1)&mask){
            auto& slot=slotsByHash[i];
            if((slot&~mask)!=epoch || get<ptr>(begin,160*(slot&mask))==p)return &slot;
        }
        return nullptr;
    }
    u8* lookup(u8* begin,u32 n,u64 cap,ptr key){
        // Only after a verified empty start. Reject missed events. Rebuild
        // on actual native relocation, without relying on the allocator.
        if(last==0){
            if(n!=threshold){reject();return nullptr;}
            clear();
            if(telemetry)counts.queues.fetch_add(1,std::memory_order_relaxed);
        }else{
            if(n<last||n-last>1){reject();return nullptr;}
            if(storageId!=uintptr_t(begin)||capacity!=cap){
                if(last!=capacity||n==last||cap<=capacity){reject();return nullptr;}
                clear();
            }
        }
        storageId=uintptr_t(begin);capacity=cap;last=n;
        if(get<ptr>(begin,0)==key)return begin;
        if(telemetry)counts.lookups.fetch_add(1,std::memory_order_relaxed);
        if(covered){
            auto p=locate(begin,key);
            if(!p){reject();return nullptr;}
            if((*p&~mask)==epoch){
                if(telemetry)counts.found.fetch_add(1,std::memory_order_relaxed);
                return begin+160*(*p&mask);
            }
        }
        // Extend lazily, stopping on the first raw match. A failed append
        // cannot create a fictitious entry: only observed rows are indexed.
        while(covered<n&&covered<limit){
            const u32 row=covered;
            auto raw=get<ptr>(begin,160*row);
            if(raw){
                auto p=locate(begin,raw);
                if(!p){reject();return nullptr;}
                if((*p&~mask)!=epoch)*p=epoch|row;
            }
            ++covered;
            if(raw==key)return begin+160*row;
        }
        return ordered(begin+160*covered,n-covered,key);
    }
};
static thread_local Directory local{};
}
[[maybe_unused]] static void report(){
    if(!areaIndex||!logging)return;
    // This is called at an existing reporting boundary, never inside the
    // queue search. Cumulative global observations may straddle an event.
    auto& c=area080::counts;
    auto started=c.started.load(std::memory_order_relaxed);
    if(!started)return;
    auto n=c.lookups.load(std::memory_order_relaxed);
    auto q=c.queues.load(std::memory_order_relaxed);
    char s[224];
    std::snprintf(s,sizeof s,"AREA_INDEX up=%llu started=%llu queues=%llu lookups=%llu found=%llu aborted=%llu",
       GetTickCount64(),started,q,n,c.found.load(std::memory_order_relaxed),c.aborted.load(std::memory_order_relaxed));
    logline(s);
}
