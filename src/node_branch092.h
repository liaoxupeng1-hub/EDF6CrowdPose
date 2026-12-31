#pragma once
// Inside nodes::flow. Observe only an already matched entry to the native world call.
// Zero = no extra read. One = unknown. Other codes are 2 + a five-bit mask.
// The snapshot describes the entry, not what a later callback actually did.
namespace branch92 {
static bool enabled=false;
struct Bin {u64 n,pre,world,post,inspect;};
static thread_local Bin bins[34]{};
static thread_local u32 seed=0;
static inline bool take(){
    auto v=seed;
    if(!v)v=GetCurrentThreadId()|1u;
    v^=v<<13;v^=v>>17;v^=v<<5;
    seed=v;
    return (v&7u)==0;
}
static __attribute__((noinline)) unsigned capture(u8* world,u8* body,u32 id){
    const DWORD saved=GetLastError();
    struct Guard{DWORD e;~Guard(){SetLastError(e);}} restore{saved};
    const uintptr_t a=uintptr_t(world),b=uintptr_t(body);
    if(a<65536||b<65536||a>0x7fffffff0000ULL||b>0x7fffffff0000ULL||
       (a&7u)||(b&15u)||(id&0xffffffu)==0xffffffu)return 1;
    u8 key[57];u64 first=0,last=0;
    if(!read(ptr(b+80),key,sizeof key)||get<u32>(key,0)!=id||!(key[4]&3)||
       !read(ptr(a+0x778),&first,8)||!read(ptr(a+0x7d0),&last,8))return 1;
    // Distinguish nonzero motion, non-self linked ID, +88 flag, nonempty
    // first/second listener heads. Do not follow either head or an ID.
    return 2u+unsigned(get<u32>(key,48)!=0)+2u*(get<u32>(key,52)!=id)+
           4u*(key[56]!=0)+8u*((first>>2)!=0)+16u*((last>>2)!=0);
}
static void report(ProbeLog& log,u64 up,u64 hz){
    for(unsigned i=0;i<34;++i){
        auto& x=bins[i];if(!x.n)continue;
        char line[360];
        snprintf(line,sizeof line,"NODE_BRANCH tid=%lu up=%llu hz=%llu code=%u n=%llu pre_ticks=%llu world_ticks=%llu post_ticks=%llu inspect_ticks=%llu",
                 GetCurrentThreadId(),up,hz,i,x.n,x.pre,x.world,x.post,x.inspect);
        log.line(line);x={};
    }
}
}
