#pragma once
// Within frame94. Three unspecialized WorldStepBegin calls, an optional
// (object, float) state driver, the bullet system and the animation stage.
// The six boundaries execute once per native call, never per candidate.
namespace route97 {
constexpr u32 at[]={0x705a7c,0x705a88,0x705a99,0x705ab2,0x704ed4,0x704efb};
constexpr u32 dest[]={0x77270,0x11d9c0,0x718ca0,0x1f6f40,0x237cf0,0x116f650};
static bool valid(){
    return crowd::sig(0x705a60,0x66,0x4c384b05)&&crowd::sig(0x704eb0,0x60,0x66b5959d)
        &&crowd::sig(dest[0],0xae,0x0c2859da)&&crowd::sig(dest[1],0x9e,0xed053f8b)
        &&crowd::sig(dest[2],9,0x1b8223ff)&&crowd::sig(dest[3],0xc8,0x42bec054)
        &&crowd::sig(dest[4],64,0x3d5f3503)&&crowd::sig(dest[5],0x21,0x841b3e86);
}
template<unsigned I,class... Args> static u64 trace(u8* owner,Args... args){
    using Call=u64(*)(u8*,Args...);
    const auto raw=Call(base+dest[I]);
    auto& s=state;
    auto& f=s.f;
    if(!on||s.nesting!=1||!f.inside||!f.leadStart||f.blockStart||f.timingCall||
       f.marks.mask!=(I<4?1u:1023u))return raw(owner,args...);
    watch99::Scope tag(I==3?watch99::state:I==4?watch99::bullet:I==5?watch99::animation:watch99::system20);
    if constexpr(I==3)step99::stateStart();
    f.timingCall=true;
    const auto begin=startClock();
    const auto result=raw(owner,args...);
    Preserve env;
    const auto dt=clock()-begin;f.timingCall=false;
    if constexpr(I==3)step99::stateEnd(dt);
    ++f.now.n[I];f.now.t[I]+=dt;
    if(dt>f.now.longest[I])f.now.longest[I]=dt;
    return result;
}
static bool install(){
    if(!lead95::requested||!enabled||!logging||!valid())return false;
    Edit patches[]={{at[0],5,(ptr)trace<0>},{at[1],5,(ptr)trace<1>},{at[2],5,(ptr)trace<2>},
                    {at[3],5,(ptr)trace<3,float>},{at[4],5,(ptr)trace<4,u8*>},{at[5],5,(ptr)trace<5>}};
    return on=commitEdits(patches,count,valid);
}
}
