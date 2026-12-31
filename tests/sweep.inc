#include <thread>
namespace testcast {
using namespace sweep;
using Fn=bool(*)(const float*,unsigned,const float*,unsigned,const Request*,Output*,Output*,void*,void*);
extern "C" bool driver(const float*,unsigned,const float*,unsigned,const Request*,Output*,Output*,void*,void*);
asm(".text\ndriver:\npush %rsi\nsubq $64,%rsp\n"
    "movq 112(%rsp),%rax\nmovq %rax,32(%rsp)\nmovq 120(%rsp),%rax\nmovq %rax,40(%rsp)\n"
    "movq 128(%rsp),%rax\nmovq %rax,48(%rsp)\nmovq 136(%rsp),%rsi\n"
    "call *144(%rsp)\naddq $64,%rsp\npop %rsi\nret\n");
struct alignas(32) Sample{
    alignas(16) Request q{};
    alignas(16) float a[16]{};
    alignas(16) float b[28]{};
    unsigned n=3;
    Sample(){
        q.mode=256;
        for(int i=0;i<3;i++)q.basis[i][i]=1;
    }
};
static void differential(){
    std::mt19937 g(722337);
    std::uniform_real_distribution<float> dist(-1,1);
    auto rnd=[&]{return dist(g);};
    auto native=Function(base+target);
    unsigned single=0,dual=0,distant=0;
    Memo memo{};
    for(unsigned k=0;k<800000;k++){
        Sample v;
        auto &q=v.q;
        v.n=3+(g()%2);
        float scale=0.125f*float(1<<(3*(k%4)));
        for(unsigned j=0;j<v.n*3;j++)v.a[j]=rnd()*scale;
        float angle=3.14f*rnd(),tilt=3.14f*rnd();
        float c=cosf(angle),s=sinf(angle),u=cosf(tilt),w=sinf(tilt);
        q.basis[0][0]=c;q.basis[0][1]=-s;
        q.basis[1][0]=s*u;q.basis[1][1]=c*u;q.basis[1][2]=-w;
        q.basis[2][0]=s*w;q.basis[2][1]=c*w;q.basis[2][2]=u;
        for(int j=0;j<3;j++){
            q.from[j]=scale*2*rnd();q.step[j]=scale*rnd()*(k%3==0?3.f:.001f);
            q.offset[j]=k%2?3000*rnd():0.f;
            for(int i=0;i<8;i++){
                float t=k%2?rnd():((i>>j)&1?.55f:-.55f);
                v.b[3*i+j]=q.offset[j]+scale*t;
            }
        }
        float rad=k%3==0?.02f:-.0125122f;
        for(int j=0;j<4;j++){q.epsilon[j]=.001f;q.radius[j]=rad;}
        float fraction=(k%257)/256.f,threshold=rnd();
        if(!disjoint(memo,v.a,v.n,v.b,8,q,fraction,false,0))continue;
        ++single;
        alignas(16) Output a{},b{};
        a.fraction=fraction;a.present=1;
        assert(!native(v.a,v.n,v.b,8,&q,&a,nullptr)&&!a.present);
        if(!disjoint(memo,v.a,v.n,v.b,8,q,fraction,true,threshold))continue;
        ++dual;
        a={};a.fraction=fraction;
        assert(!native(v.a,v.n,v.b,8,&q,&a,&b)&&!a.present);
        if(b.present){
            assert(b.distance>threshold);
            assert(!disjoint(memo,v.a,v.n,v.b,8,q,fraction,true,b.distance));
            ++distant;
        }
    }
    assert(single>100000 && dual>50000 && distant>5000);
    printf("PASS 800000 geometries, %u single and %u dual native checks, %u distant start hits, no accepted contact lost\n",single,dual,distant);
}
static void edges(){
    Sample v;
    Memo m{};
    float tri[9]={-1,2,0,2,-1,0,2,2,0};
    memcpy(v.a,tri,36);
    auto cut=[&]{return disjoint(m,v.a,v.n,v.b,8,v.q,1,false,0);};
    assert(cut());
    v.q.step[1]=-2;assert(!cut());v.q.step[1]=0;
    v.q.offset[1]=-1;assert(!cut());v.q.offset[1]=0;
    v.a[9]=-1;v.a[10]=-1;v.n=4;assert(!cut());v.n=3;
    assert(cut());v.b[0]=1;assert(!cut());v.b[0]=NAN;assert(!cut());v.b[0]=0;
    v.a[2]=NAN;assert(!cut());v.a[2]=0;
    v.q.mode=0;assert(!cut());v.q.mode=256;
    v.q.from[2]=2;v.q.step[2]=-4;assert(cut());v.q.step[1]=-2;
    assert(!cut());
    v.q.step[2]=0;assert(cut());v.q.basis[1][0]=NAN;assert(!cut());
    v.q.basis[1][0]=0;
    assert(!disjoint(m,v.a,3,v.b,8,v.q,1,true,NAN));
    assert(!disjoint(m,v.a,3,v.b,7,v.q,1,false,0));
    assert(!disjoint(m,v.a,3,v.b,8,v.q,1.1f,false,0));
    puts("PASS interval, fourth point, motion, offset, vertex, invalid and threshold guards");
}
static ptr relay;
static int nativeCalls;
static bool forceHit;
static bool mock(const float*,unsigned n,const float*,unsigned nb,const Request* q,Output* a,Output*b){
    assert(n==3 && nb==8 && q->mode==256 && b);
    nativeCalls++;a->present=forceHit;b->present=0;return forceHit;
}
static void invoke(float limit,bool expectNative){
    Sample s;
    s.q.from[0]=.6f;
    float info[32]{};info[26]=limit;
    alignas(16) Output first{},second{};
    first.fraction=1;first.present=second.present=1;
    int before=nativeCalls;
    bool answer=driver(s.a,s.n,s.b,8,&s.q,&first,&second,info,relay);
    assert(nativeCalls-before==int(expectNative) && answer==forceHit && first.present==forceHit && !second.present);
}
static uintptr_t solve(ptr taskArg,ptr ctx,ptr p,ptr d){
    assert(ctx==base && p==d);
    auto old=TlsGetValue(tls);assert(old);
    invoke(0,true);invoke(0,false);invoke(.8f,true);
    if(!taskArg){
        assert(finalize(base,base,nullptr,nullptr)==49 && old==TlsGetValue(tls));
        std::thread other([]{invoke(0,true);});other.join();
        audit=true;invoke(0,true);audit=false;
        stopped=false;
        static_cast<Memo*>(old)->checks=128;
        forceHit=true;invoke(0,true);assert(stopped);forceHit=false;invoke(0,true);
    }
    return 49;
}
// Use only separated pairs: near contacts can require an initialized world.
static void bench(){
    Sample v;
    v.a[0]=-.5f;v.a[1]=-.5f;v.a[3]=.5f;v.a[4]=-.5f;v.a[7]=.5f;
    v.q.from[0]=4;v.q.step[0]=-.5f;
    for(float &e:v.q.epsilon)e=.001f;
    for(float &r:v.q.radius)r=.02f;
    for(int i=0;i<24;i++)v.b[i]=(i/3 & (1<<(i%3)))?1.f:-1.f;
    float info[32]{};
    Memo memo{};
    assert(TlsSetValue(tls,&memo));
    constexpr int reps=100000;
    for(int change=0;change<2;change++){
        double times[2][7]{};
        for(int i=0;i<7;i++)for(int j=0;j<2;j++){
            int opt=(i+j)%2;
            memo=Memo{};
            auto start=std::chrono::steady_clock::now();
            alignas(16) Output hit{};
            hit.fraction=1;
            for(int k=0;k<reps;k++){
                v.a[0]=-.5f+float((k*change)&7)*.001f;
                v.q.offset[1]=float(k&15)*.01f;
                bool outcome=opt?driver(v.a,3,v.b,8,&v.q,&hit,nullptr,info,relay):
                    Function(base+target)(v.a,3,v.b,8,&v.q,&hit,nullptr);
                assert(!outcome&&!hit.present);
            }
            if(opt)assert(change ? memo.pause>0 : memo.pause==0);
            times[opt][i]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        }
        for(auto &row:times)std::sort(row,row+7);
        printf("Separated only (100k, median ms) A geometry %s native %.3f filtered %.3f\n",
            change?"changing":"repeated",times[0][3],times[1][3]);
    }
    assert(TlsSetValue(tls,nullptr));
}
static void integration(){
    relay=bridge<ptr>(call);
    bench();
    fakeTask=solve;fakeCast=mock;
    invoke(0,true);
    assert(Callback(get<ptr>(base,slot))(nullptr,base,nullptr,nullptr)==49);
    assert(!TlsGetValue(tls) && stopped);
    fakeTask=nullptr;fakeCast=nullptr;
    puts("PASS actual relay, threshold, nested/foreign thread, full audit, sampled mismatch stops optimization");
}
}
