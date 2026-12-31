// Private dispatcher and generated controls from actor098.py. All synthetic
// scene endpoints are the same ones used by the earlier differential tests.
#include "actor099_basis.inc"
namespace check99 {
using namespace test98;
static void differential(){
    auto& a=units[0];const auto saved=_mm_getcsr();
    unsigned tests=0,accepted=0;
    const bool wide=rows::supported();
    rows::enabled=true;
    for(int n:{45,47})for(int use=0;use<=int(wide);++use)
    for(int i=0;i<n;++i)for(int kind=0;kind<14;++kind){
        rows::wide=use;
        generate(a,n,kind==12?i:n,1,3);
        switch(kind){
        case 0:break;
        case 1:put(a.part[i],0x9c,2);break;
        case 2:put(a.part[i],0x9c,4);break;
        case 3:put(a.part[i],0xb0,uintptr_t(65535));break;
        case 4:put(a.part[i],0xb0,uintptr_t(-64));break;
        case 5:put(a.part[i],0xb0,uintptr_t(a.node[0])+1);break;
        case 6:put(a.part[i],0xb0,a.node[0]);break;
        case 7:a.ref[i]=a.bone[0];break;
        case 8:put(a.bind[i],0,u32(0x7f810000));break;
        case 9:put(a.bone[i],176,u32(0xff800000));break;
        case 10:put(a.part[i],8,uintptr_t(0));break;
        case 11:put(a.part[i],0xb0,uintptr_t(a.bind[0])-96);break;
        case 12:break;
        case 13:put(a.part[i],0x9c,2);if(i+1<n)put(a.part[i+1],8,uintptr_t(0));break;
        }
        const auto csr=unsigned(0x1f80|(gen()&0x3f)|((gen()&3)<<13)|((gen()&1)<<6)|((gen()&1)<<15));
        z::Audit h,j;rows::Batch before,after;
        memset(&before,0xe3,sizeof before);memset(&after,0x56,sizeof after);
        rows::ahead=false;_mm_setcsr(csr);
        auto r=z::prepare(a.controller,before,h,false);
        const auto expected=_mm_getcsr();
        rows::ahead=true;_mm_setcsr(csr);
        auto s=z::prepare(a.controller,after,j,false);
        assert(r==s&&_mm_getcsr()==expected);
        assert(h.active==j.active&&h.mode==j.mode&&h.first==j.first&&h.width==j.width&&h.gap.state==j.gap.state);
        if(r==z::Result::ok){
            ++accepted;
            assert(!memcmp(before.inputs,after.inputs,h.active*sizeof(proxy::Input)));
            assert(!memcmp(before.results,after.results,h.active*sizeof(proxy::Matrix)));
            assert(!memcmp(before.nodes,after.nodes,h.active*sizeof(u8*)));
        }
        ++tests;
    }
    _mm_setcsr(saved);
    assert(accepted&&accepted<tests);
    printf("PASS actor099 0.9.8 collection controls %u accepted %u declined %u AVX and wide=%d; MXCSR, repeated destinations, first rejection, aliases and inactive counts\n",tests,accepted,tests-accepted,wide);
}
}
int wmain(int argc,wchar_t** argv){
    assert(argc==4);project83::image(argv[1]);using namespace check99;
    const int mode=_wtoi(argv[3]);
    for(int i=0;i<3;i++)memcpy(armBytes[0][i],base+sites[i],5);
    assert(project83::plugin(argv[2])==0x900090000ULL);
    for(int i=0;i<3;i++)memcpy(armBytes[1][i],base+sites[i],5);
    assert(memcmp(armBytes[0][0],armBytes[1][0],5)&&memcmp(armBytes[0][2],armBytes[1][2],5));
    assert(!memcmp(armBytes[0][1],armBytes[1][1],5));
    project83::pin();prepare();
    if(mode==2||mode==3)meter();
    else {boundaries();edges();edgeActor();if(mode==1)differential();}
    return 0;
}
