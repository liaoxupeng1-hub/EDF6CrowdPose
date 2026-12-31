// Test helper for tests/large.inc. Checks the exact old 4-wide residual
// against 1..7 inputs to the new dispatch, including partial scratch on failure.
namespace tail064 {
static void check(){
    using namespace proxy;
    bool prev=wideTail;wideTail=true;
    Snapshot src[7];
    Input in[7];
    Matrix old[10],now[10];
    std::mt19937 gen(6421);
    unsigned initial=_mm_getcsr(),fallback=0,accepted=0;
    const unsigned patterns[]={0x7f800000u,0x7f812345u,0x80000000u,0x1u,
                               0x00800001u,0x7fc13245u,0x7f7fffffu,0xff800000u};
    for(unsigned t=0;t<14000;++t){
        const int n=1+int(t%7);
        for(int i=0;i<n;++i){
            for(auto m:{src[i].world.v,src[i].local.v})
                for(int k=0;k<16;++k)m[k]=float(int(gen()%20001)-10000)/1024.f;
            in[i]={src[i].local.v,src[i].world.v};
        }
        for(int i=n;i<7;++i)in[i]={nullptr,nullptr};
        if(t%3==0)memcpy(src[gen()%n].local.v+gen()%16,patterns+gen()%8,4);
        if(t%19==0)memset(src[gen()%n].world.v,0,64);
        if(t%23==0)for(int k=0;k<16;++k){
            unsigned b=gen();memcpy(src[n-1].world.v+k,&b,4);
        }
        memset(old,0x5a,sizeof old);memset(now,0x5a,sizeof now);
        unsigned mode=0x1f80u|(t%4)*0x2000u|((t/4)%2?0x8040u:0u)|(t%31==0?0x25u:0u);
        _mm_setcsr(mode);
        bool baseline=proxy::compute(in,old+1,n);
        unsigned mask=_mm_getcsr();
        _mm_setcsr(mode);
        bool actual=proxy::eight::run(in,now+1,n);
        unsigned result=_mm_getcsr();
        _mm_setcsr(initial);
        assert(actual==baseline && mask==result && !memcmp(old,now,sizeof old));
        if(n>=5)(actual?accepted:fallback)++;
    }
    assert(accepted&&fallback);
    wideTail=prev;
    printf("PASS 14000 proxy tails, 1..7, padding, flags and sentinels; 5..7 accepted=%u fallback=%u\n",accepted,fallback);
}
}
