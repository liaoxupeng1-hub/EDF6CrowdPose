// Build with actor098.py. The generated include reuses only the existing,
// isolated 0.8.7 dispatcher fixture, not its old command line main().
#include "actor098_basis.inc"

namespace test98 {
using namespace bt;
namespace z=actorProbe::berserk87;
namespace rows=z::rows98;
static void kernelControl(){
    // Independent and forced AVX paths; never change the game image or the
    // installed plugin's CPU selection. These are test process statics.
    const bool runWide=rows::supported();
    const auto saved=_mm_getcsr();
    unsigned covered=0,fast=0,declined=0;
    for(int n=4;n<=64;n++)for(int active=4;active<=n;active++)for(int seed=0;seed<5;seed++){
        auto& a=units[0];generate(a,n,active,1,3);
        if(seed==1)for(int i=1;i<n;i++)a.ref[i]=a.bone[i%3];
        if(seed==2){
            u32 p=gen();
            put(a.bind[n-1],(gen()%16)*4,p);
            put(a.bone[n-1],176+(gen()%16)*4,u32(gen()));
        }
        if(seed==3)put(a.bind[n-1],4,u32(1));
        if(seed==4)put(a.bone[n-1],176+8,u32(0x80000000));
        struct Guarded {
            u8 before[64];rows::Batch w;u8 after[64];
        };
        Guarded orig,now;
        memset(&orig,0xdc,sizeof orig);
        auto csr=u32(0x1f80|(gen()&0x3f)|((gen()&3)<<13)|((gen()&1)<<6)|((gen()&1)<<15));
        z::Audit ref;rows::enabled=false;
        _mm_setcsr(csr);
        const auto result=z::prepare(a.controller,orig.w,ref,false);
        auto expectedCSR=_mm_getcsr();
        for(int wide=0;wide<=int(runWide);++wide){
            memset(&now,0xdc,sizeof now);
            z::Audit trial;rows::enabled=true;rows::wide=wide;
            _mm_setcsr(csr);
            auto next=z::prepare(a.controller,now.w,trial,false);
            assert(result==next&&trial.active==ref.active);
            auto status=_mm_getcsr();
            if(next==z::Result::ok){
                assert(expectedCSR==status);
                assert(trial.width==(active<8?4:wide&&active>=9?16:8));
                assert(!memcmp(orig.w.inputs,now.w.inputs,active*sizeof(proxy::Input)));
                assert(!memcmp(orig.w.nodes,now.w.nodes,active*sizeof(u8*)));
                assert(!memcmp(orig.w.results,now.w.results,active*sizeof(proxy::Matrix)));
                ++fast;
            }else ++declined;
            for(auto x:now.before)assert(x==0xdc);
            for(auto x:now.after)assert(x==0xdc);
            ++covered;
        }
    }
    _mm_setcsr(saved);rows::enabled=false;rows::wide=false;
    assert(fast&&declined);
    printf("PASS %u direct admission pairs; %u accepted, %u declined, forced AVX and host wide=%d, MXCSR and canaries\n",
           covered,fast,declined,runWide);
}
static void edgeActor(){
    f::timed=false;auto& a=units[0];
    // TypeBommer vtable slot +0x28 is a tail jump through the dispatcher.
    assert(get<ptr>(base,0x17aed50+40)==base+0x358b20);
    assert(base[0x358b20]==0xe9 && base+0x358b25+get<int>(base,0x358b21)==base+0x343de0);
    full=Action(base+0x358b20);
    const auto prior=comparisons;
    for(int n=4;n<=64;++n)for(int active=4;active<=n;++active){
        generate(a,n,active,1,3);
        auto c=u32(0x1f80|((active&3)<<13)|((n&1)<<6)|((n&2)<<14));
        assert(compare(noop,c,true)==0);
    }
    for(int n:{45,47,49,64})for(int i=0;i<n;++i)for(int m:{2,4}){
        generate(a,n,n,1,3);put(a.part[i],0x9c,m);
        assert(compare(noop,0x1f80,true)==1);
    }
    for(int n:{16,45,47,49,64})for(int offset:{1,n/2,n-1})
    for(int row:{0,1})for(int lane=0;lane<16;++lane)
    for(u32 x:{u32(0xff800000),u32(0x7f800000),u32(0x7fa12345),u32(0xffc12345)}){
        generate(a,n,n,1,3);
        put(row?a.bone[offset]+176:a.bind[offset],lane*4,x);
        assert(compare(noop,0x1f80,true)==1);
    }
    for(int n:{8,16,32,45,47,49,64})for(int where:{0,n/2,n-1}){
        generate(a,n,n,1,3);memset(a.bind[where],0,16);
        assert(compare(noop,0x1f80,true)==1);
        generate(a,n,n,1,3);
        for(int k=0;k<4;k++){put(a.bind[where],48+k*4,FLT_MAX);put(a.bone[where],176+16*k,2.f);}
        if(where==0)put(a.actor,0x860,16.f);
        assert(compare(noop,0x1f80,true)==1);
    }
    printf("PASS TypeBommer 17AED50+28 -> 358B20 -> 343DE0, %u additional actor pairs, every 4..64 active tail, mode 2/4 at every slot, non-finite inputs, overflow, degenerate axes\n",comparisons-prior);
}
static u64 beat(){return 1;}
static void meter(){
    f::timed=true;
    assert(bridge<u8*>(frame94::gate)!=base+frame94::pollTarget);
    proxyTest::replace(frame94::pollTarget,(ptr)beat);
    auto pulse=bridge<frame94::Poll>(frame94::gate);
    assert(pulse()==1);
    constexpr int sizes[]={45,47,49,45,47,32};
    for(int i=0;i<6;++i)generate(units[i],sizes[i],sizes[i],1,i);
    for(int k=0;k<32768;++k)for(int i=0;i<6;++i){
        auto& a=units[i];const int n=sizes[i];
        put(a.part[n-1],0x9c,k%8==0?2:k%8==1?4:1);
        const int active=k%8==2?3:k%8==3?5:k%8==4?8:n;
        for(int j=0;j<n;++j)a.part[j][0xa4]=u8(j>=n-active);
        full(a.actor,tick);
    }
    Sleep(5050);assert(pulse()==1);
    puts("PASS Combat clock, 196608 real calls across six tables including mixed and shape fallback");
}
}
int wmain(int argc,wchar_t** argv){
    assert(argc==4);project83::image(argv[1]);using namespace test98;
    int phase=_wtoi(argv[3]);
    for(int i=0;i<3;i++)memcpy(armBytes[0][i],base+sites[i],5);
    assert(project83::plugin(argv[2])==0x900090000ULL);
    for(int i=0;i<3;i++)memcpy(armBytes[1][i],base+sites[i],5);
    assert(memcmp(armBytes[0][0],armBytes[1][0],5)&&memcmp(armBytes[0][2],armBytes[1][2],5));
    assert(!memcmp(armBytes[0][1],armBytes[1][1],5));
    project83::pin();prepare();
    if(phase==2)meter();
    else{
        boundaries();edges();edgeActor();
        if(phase==1)kernelControl();
    }
    return 0;
}
