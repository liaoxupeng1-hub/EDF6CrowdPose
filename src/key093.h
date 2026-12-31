#pragma once
// Only build cache identities here. The host still owns lookup, creation,
// input descriptors, bytecode, class linkage, resources and draw submission.
// Entries contain bounded copies of plain layout values. No COM pointers.
namespace key93 {
constexpr u32 renderer=0x2136ff0,shader=0x1117aa0,layout=0x1117ad0;
using CodeKey=u8*(*)(u8*,const u8*,u64);
using InputKey=u8*(*)(u8*,const u8*,u64,const u8*,u32);
struct Range{u32 pos,bytes,expected;};
static bool empty(){
    u64 value;
    for(u32 off:{0x80u,0x2a30u,0x2a50u,0x2a70u})
        if(!read(base+renderer+off,&value,8)||value)return false;
    return true;
}
static bool valid(){
    constexpr Range spans[]={
        {shader,38,0x4cc494b2},{layout,86,0xca3a0299},{0x111edc0,109,0x42133836},
        {0x1161cd0,828,0xd5df2702},{0x1162010,828,0x54806add},
        {0x115ed70,966,0xfcab0580},{0x115f3d0,849,0x850f8f20}
    };
    for(auto r:spans)if(!crowd::sig(r.pos,r.bytes,r.expected))return false;
    return empty();
}
// Assign one unambiguous number to each ordered sequence. The game compares
// all 8 dwords; the former layout hash and its unused neighbour are our
// slot number and non-zero domain. A raw fallback never has that domain.
constexpr unsigned maxKeys=1024,maxBytes=256*1024;
struct Entry {u32 start,length,next;};
static u8 store[maxBytes];
static Entry entries[maxKeys];
static u32 bucket[64],size=0,cursor=0;
static SRWLOCK mutex=SRWLOCK_INIT;
static bool enabled=false;
static std::atomic<u64> requests[5]{}; // PS, VS, input, same descriptor, fallback
struct Canonical {
    u8 bytes[32*88];
    u32 used;
    bool addName(uintptr_t source){
        if(source<65536||source>0x7fffffffffffull-64)return false;
        const auto mark=used++;
        unsigned at=0;
        while(at<64){
            const auto address=source+at;
            unsigned chunk=unsigned(4096-(address&4095));
            if(chunk>64-at)chunk=64-at;
            u8 local[64];
            if(!read((const void*)address,local,chunk))return false;
            for(unsigned j=0;j<chunk;j++,at++){
                const u8 c=local[j];
                if(!c){bytes[mark]=u8(at);return at!=0;}
                if(c<32||c>126||at==63)return false;
                bytes[used++]=c;
            }
        }
        return false;
    }
    bool build(const u8* values,u32 n){
        used=0;
        if(n==0||n>32||!values)return false;
        // These are exactly the same bytes already read by the native builder.
        for(u32 i=0;i<n;i++){
            const u8* p=values+32*i;
            const u32 format=get<u32>(p,12),offset=get<u32>(p,20),kind=get<u32>(p,24);
            if(!format||format>115||get<u32>(p,16)>31||(offset>=2048&&offset!=0xffffffffu)||
               kind>1||(!kind&&get<u32>(p,28)))return false;
            if(!addName(get<uintptr_t>(p,0)))return false;
            memcpy(bytes+used,p+8,24);used+=24;
        }
        return true;
    }
};
static u32 identify(const Canonical& c,bool& seen){
    // A length bin only selects candidates. Equality always checks every byte.
    auto& head=bucket[c.used%64];
    AcquireSRWLockExclusive(&mutex);
    u32 token=head;
    for(;token;token=entries[token-1].next){
        const auto& e=entries[token-1];
        if(e.length==c.used&&memcmp(store+e.start,c.bytes,c.used)==0){seen=true;break;}
    }
    if(!token&&size<maxKeys&&c.used<=maxBytes-cursor){
        entries[size]={cursor,c.used,head};
        memcpy(store+cursor,c.bytes,c.used);
        cursor+=c.used;token=++size;head=token;
    }
    ReleaseSRWLockExclusive(&mutex);
    return token;
}
static inline void complete(u8* key,const u8* code,u64 length){
    // Retain the original code digest and full length. Reuse one existing
    // DXBC header word as additional identity in the previously unwritten lane.
    const u32 extra=length>=20&&code&&get<u32>(code,0)==0x43425844?get<u32>(code,4):0;
    memcpy(key+4,&extra,4);
}
template<unsigned stage> static u8* codeKey(u8* key,const u8* code,u64 length){
    auto result=CodeKey(base+shader)(key,code,length);
    complete(key,code,length);
    if(logging)requests[stage].fetch_add(1,std::memory_order_relaxed);
    return result;
}
static u8* inputKey(u8* key,const u8* code,u64 length,const u8* values,u32 count){
    auto result=InputKey(base+layout)(key,code,length,values,count);
    const auto prior=GetLastError();
    complete(key,code,length);
    Canonical c;bool seen=false;
    const auto token=c.build(values,count)?identify(c,seen):0;
    const u32 domain=token?0x43503933u:0u;
    if(token)memcpy(key+16,&token,4);
    memcpy(key+20,&domain,4);
    if(logging){
        requests[2].fetch_add(1,std::memory_order_relaxed);
        if(seen||!token)requests[seen?3:4].fetch_add(1,std::memory_order_relaxed);
    }
    SetLastError(prior);
    return result;
}
static bool install(){
    if(!valid())return false;
    Edit calls[]={{0x1161d13,5,(ptr)codeKey<0>},{0x1162053,5,(ptr)codeKey<1>},
                  {0x115ee5c,5,(ptr)inputKey},{0x115f42e,5,(ptr)inputKey}};
    return commitEdits(calls,4,valid);
}
static __attribute__((noinline)) void report(){
    // Occasional snapshot on the observed step owner, never a resource thread.
    static u64 stamp=0,prior=~u64(0);
    auto now=GetTickCount64();
    if(now-stamp<5000)return;
    stamp=now;
    u64 v[5];
    for(unsigned i=0;i<5;i++)v[i]=requests[i].load(std::memory_order_relaxed);
    if(prior==v[0]+v[1]+v[2])return;
    const auto save=GetLastError();const auto csr=_mm_getcsr();
    u64 counts[3]={};bool ok=true;
    for(unsigned i=0;i<3;i++)ok=ok&&read(base+renderer+0x2a30+32*i,&counts[i],8);
    char text[328];ProbeLog lines;
    snprintf(text,sizeof text,"SHADER_KEYS up=%llu ps=%llu vs=%llu input=%llu seen=%llu raw=%llu valid=%u vs_size=%llu ps_size=%llu il_size=%llu",
        now,v[0],v[1],v[2],v[3],v[4],unsigned(ok),counts[0],counts[1],counts[2]);
    lines.line(text);lines.flush();lines.close();
    prior=v[0]+v[1]+v[2];
    _mm_setcsr(csr);SetLastError(save);
}
static inline void poll(){if(enabled&&logging)report();}
}
