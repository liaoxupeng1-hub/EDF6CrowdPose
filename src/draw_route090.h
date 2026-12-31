#pragma once
// Inside pieceBatch. A program counter identifies a native caller family only.
// No addresses, object IDs, or mesh pointers are recorded in the counters.
namespace trace90 {
struct Delivery {
    u32 site; u8 op; int offset;
    u8* relay;ptr handler;
    bool pin(u32 at,u8 code,ptr expected){
        site=at;op=code;offset=get<int>(base,site+1);
        relay=(u8*)(uintptr_t(base)+site+5+intptr_t(offset));
        handler=expected;
        u8 sig[14];return base[site]==op&&read(relay,sig,14)&&get<u32>(sig,0)==0x25ff&&
            !get<u16>(sig,4)&&get<ptr>(sig,6)==handler;
    }
    bool same()const{
        // Both relays belong to permanent, committed plugin pages. Reject a
        // later redirect before consulting any target, never follow its bytes.
        return base[site]==op&&get<int>(base,site+1)==offset&&
               get<u32>(relay,0)==0x25ff&&!get<u16>(relay,4)&&get<ptr>(relay,6)==handler;
    }
};
static Delivery head{},tail{};static bool ready=false;
static void identify(ptr entry){
    ready=head.pin(0x1104131,0xe8,(ptr)drawPose)&&tail.pin(0x1104165,0xe9,entry);
}
static inline unsigned source(ptr caller){
    auto r=uintptr_t(caller)-uintptr_t(base);
    if(r<5||r>=imageSize)return 0;
    unsigned group=0;
    switch(r){
    case 0x966528:group=1;break; // scene LOD, not necessarily a map object
    case 0x1763ab:case 0x1763f0:group=2;break; // tree-related helper
    case 0x2c86fd:group=3;break; // drop manager
    case 0x2c533d:group=4;break; // shell
    case 0x6bfaa0:case 0x6bfadc:case 0x6bfaff:case 0x6bfb70:case 0x6c2c6d:group=5;break;
    case 0x10f1ec5:case 0x10f1ef0:group=6;break; // EFS model
    case 0x22f774:case 0x264003:case 0x264d43:case 0x26a7ee:case 0x26e234:
    case 0x27168f:case 0x295d0e:case 0x295d3a:case 0x295f04:case 0x295fb1:
    case 0x2a0fa9:case 0x2a80b3:case 0x2accf9:case 0x2acd25:case 0x2acd4e:
    case 0x2acd77:group=7;break;
    case 0x7f38a0:case 0x7f38ce:case 0x7f4e6f:case 0x7f4e99:case 0x7f7da9:
    case 0x7f7dd7:case 0x803f87:case 0x803fb1:case 0x93cc89:case 0x93ccbe:
    case 0x93cd48:case 0x93cd79:group=8;break;
    case 0x150052:case 0x15011c:case 0x150147:group=9;break;
    default:return 0;
    }
    return base[r-5]==0xe8&&intptr_t(r)+get<int>(base,u32(r-4))==0x1104100?group:0;
}
struct Count {
    u64 n,flag,empty,one,many,parts,hidden,rigid,binds,selections,refused,states,flushes,draws;
    u64 adjacent,multi,applyTicks,stateTicks,drawTicks,bad;
};
static thread_local Count rows[10][2][5][3]{};
static __attribute__((noinline)) void sample(ptr ret,unsigned n,u8* a,u8* b,u32 m,u8* sk,u8* poses,u8 flag,pass83::Detail& d){
    // Entered only after the existing list/guard checks. The regular deep
    // counter remains the authoritative parent and is updated exactly once.
    const bool linked=ready&&tail.same()&&head.same();
    const auto owner=linked?source(ret):0;
    const auto bone=linked&&n?(n==1?1:2):0;
    auto& row=rows[owner][unsigned(palette081::watch.main)][m][bone];
    pass83::material91::Scope scope(owner,bone,m,palette081::watch.main);
    const auto p=d;
    pass83::execute<true>(a,b,m,sk,poses,flag,&d);
    const auto draws=d.draws-p.draws,states=d.states-p.states,adjacent=d.adjacent-p.adjacent;
    scope.finish(owner,bone,draws,states,d.applyTicks-p.applyTicks);
    ++row.n;row.flag+=flag!=0;row.empty+=draws==0;row.one+=draws==1;row.many+=draws>=2;
    row.parts+=d.items-p.items;row.hidden+=d.hidden-p.hidden;row.rigid+=d.rigid-p.rigid;
    row.binds+=d.bound-p.bound;row.selections+=d.choices-p.choices;row.refused+=d.denied-p.denied;
    row.states+=states;row.flushes+=d.flushes-p.flushes;row.draws+=draws;
    row.adjacent+=adjacent;row.multi+=d.multi-p.multi;row.applyTicks+=d.applyTicks-p.applyTicks;
    row.stateTicks+=d.stateTicks-p.stateTicks;row.drawTicks+=d.drawTicks-p.drawTicks;
    row.bad+=draws!=states+adjacent||d.lists!=p.lists+1||states<2*(d.multi-p.multi)||
        d.flushes-p.flushes>draws||d.items-p.items!=d.choices-p.choices+d.hidden-p.hidden;
}
static void report(ProbeLog& log,u64 up,u64 hz){
    if(pass83::material91::enabled)pass83::material91::output(log,up,hz);
    const auto tid=GetCurrentThreadId();
    char buf[884];
    for(unsigned src=0;src<10;++src)for(unsigned inMain=0;inMain<2;++inMain)
    for(unsigned mode=0;mode<5;++mode)for(unsigned bone=0;bone<3;++bone){
        auto& r=rows[src][inMain][mode][bone];if(!r.n)continue;
        snprintf(buf,sizeof buf,"DRAW_ROUTE tid=%lu up=%llu hz=%llu source=%u main=%u mode=%u bone=%u n=%llu flag=%llu empty=%llu one=%llu many=%llu parts=%llu hidden=%llu rigid=%llu binds=%llu selections=%llu refused=%llu states=%llu flushes=%llu draws=%llu adjacent=%llu multi=%llu apply_ticks=%llu state_ticks=%llu draw_ticks=%llu bad=%llu",
            tid,up,hz,src,inMain,mode,bone,r.n,r.flag,r.empty,r.one,r.many,r.parts,r.hidden,r.rigid,r.binds,r.selections,r.refused,
            r.states,r.flushes,r.draws,r.adjacent,r.multi,r.applyTicks,r.stateTicks,r.drawTicks,r.bad);
        log.line(buf);r={};
    }
}
}
