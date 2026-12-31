#pragma once
// Four pairs of machine-specific callers, sharing the synchronous paths.
// No global changes to 1100B90, 6ED800 or the BasicAnimationCharacter calls.
namespace mechanical {
struct Site {
    u32 start,bytes,hash,pose,body;
    const char* family;
};
constexpr Site sites[]={
    {0x52f724,50,0x16f70b24,0x52f73e,0x52f74a,"UfoSmall507"},
    {0x53780a,50,0x74991bc3,0x537824,0x537830,"UfoSmall515"},
    {0x31f715,47,0x3065217f,0x31f72c,0x31f738,"Deiroi"},
    {0x32845d,54,0x73f0463e,0x32847b,0x328487,"DeiroiFootParts"}
};
static bool valid(){
    // The core transaction already validated and may have redirected its own
    // insect / humanoid sites and the optional inner ProxyBox call.
    for(auto& site:sites)
        if(!crowd::sig(site.start,site.bytes,site.hash))return false;
    struct Owner {u32 vt,update;};
    constexpr Owner roots[]={{0x17cc2a8,0x52ef70},{0x17cc838,0x5371c0},
        {0x17aa648,0x31f6f0},{0x17ab4b0,0x328410},{0x17ab118,0x32b210},{0x17ab770,0x32dae0}};
    for(auto r:roots)if(get<ptr>(base,r.vt+5*8)!=base+r.update)return false;
    return crowd::sig(0x1100b90,61,0x2aa6258e)&&crowd::sig(0x1100010,473,0x5853b865)&&
           crowd::sig(0x6ed800,1170,0x5baf1021)&&crowd::sig(0x511c0,758,0xfd55aae2)&&
           crowd::sig(0x109b50,42,0x2e78e3b8)&&crowd::sig(0xdac5b0,3,0x9b77e60d)&&
           crowd::sig(0xdb04b0,3,0x9b77e60d);
}
// Only the logging profile uses these entry witnesses. A routed request
// can still take the common native fallback on its live inputs.
template<unsigned I,bool Body>
static void witness(u64 n){
    static std::atomic<bool> seen{};
    if(seen.load(std::memory_order_relaxed)||seen.exchange(true,std::memory_order_relaxed))return;
    char msg[128];
    snprintf(msg,sizeof msg,"USED MechanicalPose family=%s routed %s=%llu",sites[I].family,Body?"parts":"bones",n);
    logline(msg);
}
template<unsigned I>static void pose(u8* sk,const u8* root){
    const auto n=get<u64>(sk,32);
    if(n<4||n>1024)return enemyPose::Fn(base+0x1100b90)(sk,root);
    if constexpr(I<4)witness<I,false>(n);
    if(actorProbe::requested)return actorProbe::skeleton(sk,root);
    enemyPose::update(sk,root);
}
template<unsigned I>static void body(u8* c){
    const auto n=get<u64>(c,0x88);
    if(n<4||n>proxy::maxNodes)return Sync(base+0x6ed800)(c);
    if constexpr(I<4)witness<I,true>(n);
    if(actorProbe::requested)return actorProbe::physics(c);
    proxy::update(c);
}
static bool install(){
    if(!valid())return false;
    constexpr enemyPose::Fn skeletons[]={pose<0>,pose<1>,pose<2>,pose<3>};
    constexpr Sync parts[]={body<0>,body<1>,body<2>,body<3>};
    Edit edits[8]{};
    for(int i=0;i<4;i++){
        edits[2*i]={sites[i].pose,5,(ptr)(logging?skeletons[i]:pose<4>)};
        edits[2*i+1]={sites[i].body,5,(ptr)(logging?parts[i]:body<4>)};
    }
    return commitEdits(edits,8,valid);
}
}
