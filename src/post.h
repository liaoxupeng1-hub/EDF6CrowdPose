#pragma once
// EDF.dll 678CCB46. Specialize only calls in the three character listeners.
// Never change the shared event dispatcher or the native math functions.
namespace post {
constexpr u32 reader=0x18bc9c0;
constexpr u32 decodeSites[]={0x6dacd0,0x6f127a,0x11b9552};
constexpr u32 lookups[]={0x6dac96,0x6dacef};
using Native=u8*(*)(u8*,u8*,u8*);
using Find=u8*(*)(u8*,u32);
using Math=void(*)(u8*,u8*,u8*,u8*,int,u8*);
static inline bool standard(const u8* world){
    const auto vt=base+reader;
    return get<ptr>(world,32)==vt && get<ptr>(vt,104)==base+0xdac200 &&
           get<ptr>(vt,128)==base+0xdab170 && get<ptr>(vt,248)==base+0xdaba20;
}
static inline bool propertyReader(const u8* world){
    return standard(world) && get<ptr>(base+reader,232)==base+0xdab360;
}
static bool sharedOK(){
    return get<ptr>(base+reader,104)==base+0xdac200
        && get<ptr>(base+reader,128)==base+0xdab170
        && get<ptr>(base+reader,248)==base+0xdaba20
        && crowd::sig(0xdac200,52,0x89a675ae)&&crowd::sig(0xdab170,19,0x25d72738)
        && crowd::sig(0xdaba20,15,0xeeb53458)&&crowd::sig(0xdd2480,265,0xd1469f69)
        && crowd::sig(0xd6a2e0,14,0x28bf98a2)&&crowd::sig(0xdd4230,1404,0xa4c313a8)
        && crowd::sig(0x990da0,122,0x70669377)&&crowd::sig(0x990e90,122,0x94ba6ea8);
}
static bool canDecode(){
    return sharedOK() && crowd::sig(0x6dacbd,38,0xebc46239)
        && crowd::sig(0x6f123d,81,0x53d0b805)&&crowd::sig(0x11b94f0,122,0xa0d492e5);
}
// The original validates side B, then side A. Keep the entire ID, including
// the generation, and touch the motion table only after both checks pass.
static inline u8* row(u8* all,u32 count,u32 id){
    const auto i=id&0xffffffu;
    if(i==0xffffffu||i>=count)return nullptr;
    u8* r=all+176ull*i;
    return ((r[84]&3)&&get<u32>(r,80)==id)?r:nullptr;
}
static std::atomic<bool> seenDecode{},seenReuse{};
static __attribute__((noinline)) void witness(std::atomic<bool>& hit,const char* message){
    if(hit.exchange(true,std::memory_order_relaxed))return;
    const auto state=_mm_getcsr();
    const auto error=GetLastError();
    logline(message);
    SetLastError(error);
    _mm_setcsr(state);
}
static u8* decode(u8* event,u8* world,u8* result){
    if(get<u32>(event,48)!=0xffffffffu)return event+48;
    auto original=Native(base+0xdd2480);
    if(!standard(world))return original(event,world,result);
    auto bodies=get<u8*>(world,56);
    auto n=get<u32>(world,64);
    auto b=row(bodies,n,get<u32>(event,12));
    if(!b)return nullptr;
    auto a=row(bodies,n,get<u32>(event,8));
    if(!a)return nullptr;
    int j=get<int>(b,128),i=get<int>(a,128);
    if(j<0||i<0)return original(event,world,result);
    auto motions=get<u8*>(world,376);
    auto link=get<u8*>(event,32);
    auto source=get<u8*>(link,32)+get<u16>(link,40);
    Math(base+0xd6a2e0)(source,world+0x540,motions+128ull*j,motions+128ull*i,(world[0x898]&24)==0,result);
    if(logging&&!seenDecode.load(std::memory_order_relaxed))witness(seenDecode,"USED PostDecode compressed");
    return result;
}
// A pair of leaf adapters supplies a pointer to Cling's OWN stack local
// at RSP+30h and the unchanged listener context in R15. On entry to either
// adapter RSP includes the return address. Neither adapter adjusts RSP or
// modifies nonvolatile registers. No thread-local or cross-event pointer.
// The verified caller writes that same local after the second lookup. Early
// exits never read it. Decode's native output starts at caller RSP+70h.
extern "C" __attribute__((noinline,noclone,used)) u8* CP071_first(u8* world,u32 id,u8** slot,u8* listener){
    auto body=Find(base+0x11ad2e0)(world,id);
    auto sys=get<u8*>(world,0x58);
    *slot=(sys&&listener&&sys==get<u8*>(listener,0)&&propertyReader(sys))?body:nullptr;
    return body;
}
extern "C" __attribute__((noinline,noclone,used)) u8* CP071_second(u8* world,u32 id,u8** slot,u8* listener){
    auto body=*slot;
    if(body&&listener&&get<u8*>(body,0x100)==world&&get<u32>(body,0xf0)==id&&
       get<u8*>(world,0x58)==get<u8*>(listener,0)){
        if(logging&&!seenReuse.load(std::memory_order_relaxed))witness(seenReuse,"USED ClingReuse local");
        return body;
    }
    return Find(base+0x11ad2e0)(world,id);
}
__attribute__((naked,noinline,noclone)) static u8* first(u8*,u32){
    asm("lea 0x38(%rsp),%r8\nmov %r15,%r9\njmp CP071_first");
}
__attribute__((naked,noinline,noclone)) static u8* second(u8*,u32){
    asm("lea 0x38(%rsp),%r8\nmov %r15,%r9\njmp CP071_second");
}
static bool canReuse(const u8* ownDecode){
    return sharedOK() && ant::batch::valid() && crowd::sig(0x11ad2e0,96,0x8283f767) &&
           crowd::sig(0x6dac10,192,0x2e3b4322) && crowd::sig(0x6dacd5,377,0xdcb88278) &&
           (ownDecode?match(decodeSites[0],ownDecode,5):crowd::sig(decodeSites[0],5,0x9b92f406));
}
static void enable(bool requested,bool reuse){
    Edit calls[]={{decodeSites[0],5,(ptr)decode},{decodeSites[1],5,(ptr)decode},{decodeSites[2],5,(ptr)decode}};
    const u8* mine=nullptr;
    if(requested){
        if(canDecode()&&commitEdits(calls,3,canDecode)){
            mine=calls[0].replacement;
            logline("ACTIVE PostDecode");
        }else logline("REFUSED PostDecode");
    }
    if(reuse){
        auto valid=[&]{return canReuse(mine);};
        Edit pair[]={{lookups[0],5,(ptr)first},{lookups[1],5,(ptr)second}};
        logline(valid()&&commitEdits(pair,2,valid)?"ACTIVE ClingReuse":"REFUSED ClingReuse");
    }
}
}
