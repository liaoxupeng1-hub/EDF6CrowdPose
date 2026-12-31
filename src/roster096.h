#pragma once
// Only the four list removals for an expired registry entry, under the
// existing game lock. Never read through a list element or keep its address.
namespace roster96 {
using Erase=void(*)(u8*,u64);
constexpr u32 target=0x119b040;
constexpr u32 sites[]={0x1196176,0x1196186,0x1196196,0x11961a6};
static bool active=false;
static bool capable(){
    unsigned a,b,c,d;
    return support()&&__get_cpuid_count(7,0,&a,&b,&c,&d)&&(b&bit_AVX2);
}
static bool valid(){
    return crowd::sig(0x1196166,74,0x414a7801)&&crowd::sig(target,223,0x333bf77f)
        &&crowd::sig(0x1195f20,42,0x0f0ac49b)&&crowd::sig(0x11966fb,51,0xda647271)
        &&crowd::sig(0x50bc0,30,0xe1bead05)&&crowd::sig(0x50be0,36,0x683dc54);
}
struct Samples{u64 n,slots,ticks,removed;};
struct Counts{
    u64 calls,foreign,lanes,reduced,deleted;
    Samples bins[3][2];
    u32 seed;
};
static thread_local Counts stats{};
static inline bool eligible(const u8* row,const u8* data,u64 n){
    const auto a=uintptr_t(data);
    return n<=65536&&get<u64>(row,16)>=n&&a>=65536&&!(a&7)
        &&a<=0x7fffffffffffULL-n*8&&separate(data,8*n,row,32);
}
#pragma GCC push_options
#pragma GCC target("avx2,no-fma")
static inline unsigned matches(__m256i x,__m256i v){
    return unsigned(_mm256_movemask_pd(_mm256_castsi256_pd(_mm256_cmpeq_epi64(x,v))));
}
// Exact pointer comparisons. Read only complete 4-entry blocks. After the
// first removal, an unmatched block moves to a strictly earlier position.
// Do not zero the spare tail: its bytes are part of the native result.
static __attribute__((noinline)) u64 compact(u8* row,u8* data,u64 n,u64 key){
    const auto value=_mm256_set1_epi64x(static_cast<long long>(key));
    u64 readAt=0,writeAt=0;
    while(readAt+16<=n){
        const auto p=reinterpret_cast<const __m256i*>(data+8*readAt);
        const auto a=_mm256_loadu_si256(p),b=_mm256_loadu_si256(p+1);
        const auto c=_mm256_loadu_si256(p+2),d=_mm256_loadu_si256(p+3);
        auto ab=_mm256_or_si256(_mm256_cmpeq_epi64(a,value),_mm256_cmpeq_epi64(b,value));
        auto cd=_mm256_or_si256(_mm256_cmpeq_epi64(c,value),_mm256_cmpeq_epi64(d,value));
        if(_mm256_movemask_epi8(_mm256_or_si256(ab,cd)))break;
        readAt+=16;
    }
    writeAt=readAt;
    for(;readAt+4<=n;readAt+=4){
        auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(data+8*readAt));
        auto mask=matches(x,value);
        if(!mask){
            if(writeAt!=readAt)_mm256_storeu_si256(reinterpret_cast<__m256i*>(data+8*writeAt),x);
            writeAt+=4;
        }else{
            for(unsigned j=0;j<4;++j)if(!(mask&(1u<<j))){
                if(writeAt!=readAt+j)memcpy(data+8*writeAt,data+8*(readAt+j),8);
                ++writeAt;
            }
        }
    }
    for(;readAt<n;++readAt){
        const u64 cur=get<u64>(data,u32(8*readAt));
        if(cur==key)continue;
        if(writeAt!=readAt)memcpy(data+8*writeAt,&cur,8);
        ++writeAt;
    }
    memcpy(row+24,&writeAt,8);
    return writeAt;
}
#pragma GCC pop_options
static __attribute__((noinline)) void observed(u8* row,u8* data,u64 n,u64 key){
    const auto raw=Erase(base+target);
    const auto csr=_mm_getcsr();const auto err=GetLastError();
    auto& t=stats;++t.calls;t.lanes+=n;
    if(!t.seed)t.seed=0xa279685du^GetCurrentThreadId();
    const bool timed=ant::select(t.seed,15);
    const bool control=timed&&(t.seed&16);
    const auto begin=timed?frame94::clock():0;
    u64 used;
    if(control){raw(row,key);used=get<u64>(row,24);}
    else used=compact(row,data,n,key);
    if(timed){
        const auto end=frame94::clock();
        auto& b=t.bins[n<256?0:n<1024?1:2][control?0:1];
        ++b.n;b.slots+=n;b.ticks+=end-begin;b.removed+=n-used;
    }
    t.reduced+=used<n;t.deleted+=n-used;
    _mm_setcsr(csr);SetLastError(err);
}
static void erase(u8* row,u64 key){
    auto n=get<u64>(row,24);
    if(!n){memcpy(row+24,&n,8);return;}
    auto data=get<u8*>(row,8);
    if(!eligible(row,data,n)){
        if(n>=64&&logging){frame94::Preserve env;++stats.calls;++stats.foreign;}
        return Erase(base+target)(row,key);
    }
    if(n<4){
        u64 keep=0;
        for(u32 i=0;i<n;++i){
            auto x=get<u64>(data,i*8);
            if(x==key)continue;
            if(i!=keep)memcpy(data+8*keep,&x,8);
            ++keep;
        }
        memcpy(row+24,&keep,8);
        return;
    }
    if(n>=64&&logging)return observed(row,data,n,key);
    compact(row,data,n,key);
}
static void report(ProbeLog& log,u64 up){
    if(!active)return;
    auto& t=stats;char buf[384];
    snprintf(buf,sizeof buf,"ROSTER tid=%lu up=%llu calls=%llu min=64 reject=%llu slots=%llu hit=%llu removed=%llu",
        GetCurrentThreadId(),up,t.calls,t.foreign,t.lanes,t.reduced,t.deleted);
    log.line(buf);
    for(int i=0;i<3;++i){
        auto& a=t.bins[i][0];auto& b=t.bins[i][1];if(!a.n&&!b.n)continue;
        snprintf(buf,sizeof buf,"ROSTER_COST tid=%lu up=%llu bin=%d original=%llu oslots=%llu oticks=%llu odel=%llu fast=%llu fslots=%llu fticks=%llu fdel=%llu",
                 GetCurrentThreadId(),up,i,a.n,a.slots,a.ticks,a.removed,b.n,b.slots,b.ticks,b.removed);
        log.line(buf);
    }
    const auto seed=t.seed;t={};t.seed=seed;
}
static bool install(){
    if(!capable()||!valid())return false;
    Edit group[4]{};
    for(int i=0;i<4;++i)group[i]={sites[i],5,(ptr)erase};
    return active=commitEdits(group,4,valid);
}
}
