#pragma once
// Included inside frame94. Entry and exit are measured without changing
// any original virtual dispatch, phase loop, worker queue, clock or lock.
// No new points on a per-object loop. A failed install only drops this probe.
namespace boundary96 {
using Pair=u64(*)(u8*,u8*);
using Single=u64(*)(u8*);
constexpr u32 pc[]={0x11990b0,0x11990fd,0x1199144,0x11991fa,0x1199232,0x1199274,0x11992e0,0x119931a};
constexpr u32 dest[]={0x1193c70,0x1195f20,0xdb04b0,0x1197090,0x1195f20,0xdb04b0,0x11bebe0,0x1197090};
static bool valid(){
    static constexpr u32 chunks[][3]={
        {0x11990a8,18,0x52562f26},{0x11990fa,8,0x683285a9},{0x119913d,17,0x04298122},
        {0x11991f7,19,0x2e340b86},{0x119922f,15,0x3fcb153a},{0x119926d,21,0x9ac81713},
        {0x11992d6,15,0x8b53db47},{0x1199317,13,0x234bf98e},{0x1193c70,80,0x07165de3},
        {0x1195f20,42,0x0f0ac49b},{0xdb04b0,3,0x9b77e60d},{0x1197090,51,0x19ddd9c2},
        {0x11bebe0,44,0x5b0981af}};
    for(auto& c:chunks)if(!crowd::sig(c[0],c[1],c[2]))return false;
    return true;
}
template<unsigned K>static inline void mark(){
    Preserve env;
    if(!lead95::requested||!enabled)return;
    auto& s=state;
    if(s.nesting==1&&s.f.inside&&s.f.leadStart&&!s.f.blockStart){
        const u64 now=clock();
        s.f.marks.put(K,now);
        if constexpr(K==0)watch99::advance(unsigned(s.f.a.ends+1),watch99::system20);
        if constexpr(K==1||K==10)watch99::publish(watch99::lead);
        if constexpr(K==7){
            watch99::publish(watch99::objects20);
            step99::start(step99::row,now);
        }
        if constexpr(K==8){
            step99::end(step99::row,now);
            watch99::publish(watch99::dispatch);
        }
        if constexpr(K==9)watch99::publish(watch99::system38);
    }
}
template<int I>static u64 pairCall(u8* a,u8* b){
    static_assert(I==0||I==6);
    if constexpr(I==0)mark<0>();
    const auto ret=Pair(base+dest[I])(a,b);
    if constexpr(I==0)mark<1>();else mark<9>();
    return ret;
}
template<int I,unsigned K,bool Both=false>static u64 call(u8* a){
    mark<K>();
    const auto ret=Single(base+dest[I])(a);
    if constexpr(Both)mark<K+1>();
    return ret;
}
static bool install(){
    if(!enabled||!valid())return false;
    Edit e[]={{pc[0],5,(ptr)pairCall<0>},{pc[1],5,(ptr)call<1,2,true>},
              {pc[2],5,(ptr)call<2,4>},{pc[3],5,(ptr)call<3,5>},
              {pc[4],5,(ptr)call<4,6,true>},{pc[5],5,(ptr)call<5,8>},
              {pc[6],5,(ptr)pairCall<6>},{pc[7],5,(ptr)call<7,10>}};
    return lead95::requested=commitEdits(e,8,valid);
}
}
