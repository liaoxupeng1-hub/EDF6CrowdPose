#include <cfloat>
#include "../src/loader.h"
#include <immintrin.h>
#include <cassert>
#include <random>
#include "../src/sweep.h"
using namespace sweep;
struct alignas(32) Item{Request q;float a[12],b[24];};
static Item fixture[256];
static volatile unsigned sink;
static void check(){
    auto* page=(u8*)VirtualAlloc(nullptr,8192,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    assert(page);DWORD old;assert(VirtualProtect(page+4096,4096,PAGE_NOACCESS,&old));
    for(unsigned n:{3u,4u}){
        auto* x=page+4096-12*n;auto& q=fixture[7].q;
        memcpy(x,fixture[7].a,n*12);
        Memo m{};exact99=true;
        assert(prepare(m,(float*)x,n,q));
        assert(sameInputs(m,(float*)x,n,q));
        for(unsigned i=0;i<(12*n+80)*8;i++){
            auto p=i<n*96?x+i/8:((u8*)&q)+i/8-n*12;
            *p^=1u<<(i&7);
            assert(!sameInputs(m,(float*)x,n,q));
            *p^=1u<<(i&7);
        }
        assert(sameInputs(m,(float*)x,n,q));
    }
    VirtualFree(page,0,MEM_RELEASE);
    std::mt19937 gen(7669);
    Memo m[2]{};
    for(unsigned j=0;j<160000;j++){
        auto& it=fixture[gen()%256];unsigned n=3+(gen()&1);
        float fraction=(gen()&32)?.5f:1.f;
        const unsigned csr=_mm_getcsr();
        for(int k=0;k<3;++k){
            if(k==1)it.q.offset[0]=float(gen()%10);
            if(k==2){it.q.step[0]+=0.25f;it.a[4]+=0.0001f;}
            bool value[2];unsigned flags[2];
            for(int a=0;a<2;++a){
                exact99=a;_mm_setcsr(csr);
                value[a]=disjoint(m[a],it.a,n,it.b,8,it.q,fraction,j&1,.2f);
                flags[a]=_mm_getcsr();
            }
            assert(value[0]==value[1]&&flags[0]==flags[1]);
            assert(m[0].size==m[1].size&&m[0].rebuilt==m[1].rebuilt);
            assert(!memcmp(&m[0],&m[1],offsetof(Memo,checks)));
        }
        _mm_setcsr(csr);
    }
}
static __attribute__((noinline)) u64 timed(bool on,unsigned shape,unsigned variation){
    exact99=on;
    Memo m{};
    LARGE_INTEGER a,b;
    unsigned ans=0;
    QueryPerformanceCounter(&a);
    for(unsigned j=0;j<120000;j++){
        unsigned k=j&255;
        auto& in=fixture[variation==0?0:variation==1?k>>5:variation==2?k:0];
        auto& q=variation==3?fixture[k].q:in.q;
        ans+=disjoint(m,in.a,shape,fixture[k].b,8,q,1,j&1,.01f);
    }
    QueryPerformanceCounter(&b);
    sink=ans;
    return b.QuadPart-a.QuadPart;
}
int main(){
    if(!__builtin_cpu_supports("avx"))return 3;
    std::mt19937 gen(682);
    for(auto& it:fixture){
        auto& q=it.q;q.mode=256;q.from[0]=float(gen()%9);
        for(unsigned i=0;i<3;i++)q.basis[i][i]=1;
        for(float& a:it.a)a=(int(gen()%400)-200)*.01f;
        for(float& b:it.b)b=(int(gen()%400)-200)*.01f;
    }
    check();
    puts("PASS 480000 query pairs and 1952 single-bit flips, 3/4-point guard pages");
    for(int r=-2;r<24;r++)for(unsigned k=0;k<8;k++){
        unsigned test=(k+unsigned(r+2))%8,shape=3+(test&1),variant=test>>1;
        u64 values[2]{};unsigned expected=0;
        for(unsigned a=0;a<4;a++){
            const auto arm=unsigned((a==0||a==3)^(r&1));
            values[arm]+=timed(arm,shape,variant);
            if(!a)expected=sink;
            assert(sink==expected);
        }
        if(r>=0)printf("%d,%u,%u,%llu,%llu,%u\n",r,shape,variant,values[0],values[1],expected);
    }
}
