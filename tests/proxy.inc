namespace proxyTest {
template<int N>struct alignas(16) Bytes{u8 b[N];};
using Node=Bytes<176>;
constexpr int limit=1025;
static Bytes<192> parts[limit];
static Bytes<256> bones[limit];
static Bytes<80> binds[limit];
static Bytes<288> bodies[limit];
static u8* indirection[limit];
static Node nodes[limit],initial[limit],reference[limit];
static Bytes<512> ctrl,live,expected;
static Bytes<128> scene,world;
static ptr sentinel,slots[18];
static DWORD owner;
struct Call{int kind,id;u8 data[64];double xyz[4];};
static Call trace[2*limit+3],baseline[2*limit+3];
static int last;
static bool timed;
static void note(int op,int id=0,ptr m=nullptr,ptr tr=nullptr){
    if(timed)return;
    assert(owner==GetCurrentThreadId() && last<2*limit+3);
    auto &row=trace[last++];
    row={};row.kind=op;row.id=id;
    if(m)memcpy(row.data,m,op==3?32:64);
    if(tr)memcpy(row.xyz,tr,32);
}
static void activate(ptr){note(1);}
static void deactivate(ptr){note(2);}
static void bounds(ptr,ptr box){note(3,0,box);}
static void submit(ptr,int id,ptr m,ptr xyz,int arg){assert(arg==1);note(4,id,m,xyz);}
static void rigid(ptr,ptr m,float){note(5,0,m);}
static ptr velocity(ptr){static float v[4]{1};return v;}
static void replace(int off,ptr fun){
    u8 j[14];jump(j,fun);checks::patchTail(off,j,14);
}
static void setup(int n,int trial){
    static std::mt19937 rng(2401);
    ctrl={};put(ctrl.b,0xc0,scene.b);put(ctrl.b,0x78,parts);put(ctrl.b,0x88,u64(n));
    put(ctrl.b,0x110+0x68,trial%17?world.b:(u8*)nullptr);
    put(ctrl.b,0x110+0xa0,&sentinel);
    sentinel=n?(ptr)nodes:(ptr)&sentinel;
    auto value=[&]{return (int(rng()%127)-63)*.01357f;};
    for(int i=0;i<n;i++){
        auto r=parts[i].b;auto b=binds[i].b;auto a=bones[i].b;
        auto node=nodes[i].b;
        indirection[i]=a;
        put(r,8,b);put(r,0x50,bodies[i].b);
        put(r,0xb0,(i>0&&trial%7==0&&i%3==1)?nodes[i-1].b:node);
        put(r,0x9c,trial%11==0&&i==1?2:1);
        r[0xa4]=trial%5==0&&i%5==1?0:1;
        put(b,0x40,indirection+i);
        put(bodies[i].b,0x100,scene.b);put(bodies[i].b,0xf0,i);
        for(int j=0;j<16;j++){put(a,176+4*j,value());put(b,4*j,value());put(node,96+4*j,value());}
        if(i==0){
            if(trial%19==0)memset(b,0,16);
            if(trial%23==0)put(a,176,0x7fc12345u);
            if(trial%43==0)put(b,36,INFINITY);
            if(trial%29==0)put(b,8,-0.f);
        }
        put(node,0,i+1<n?(ptr)nodes[i+1].b:(ptr)&sentinel);
        put(node,16,bodies[i].b);
        node[160]=(trial%13==0||i%13==12)?0:1;
        for(int j=0;j<8;j++)put(node,32+4*j,value());
    }
}
static void run(bool production=false){
    owner=GetCurrentThreadId();
    replace(0x11b0940,(ptr)activate);replace(0x11b1710,(ptr)deactivate);
    replace(0xda08e0,(ptr)bounds);replace(0x11b1300,(ptr)velocity);replace(0x11b0ab0,(ptr)rigid);
    put(scene.b,88,world.b);put(world.b,24,slots);slots[17]=(ptr)submit;
    if(!production){proxy::initialize();assert(proxy::aux.work);}
    auto stock=Sync(base+0x6ed800);
    u8 boxDefault[5],boxCurrent[5];
    assert(relcall(base+proxyBox::site,base+0x652f0,boxDefault));
    memcpy(boxCurrent,base+proxyBox::site,5);
    const bool compareBox=memcmp(boxDefault,boxCurrent,5)!=0;
    int variants[]={0,1,3,4,5,8,12,15,19,20,21,24,32,39,64,65,117,255,256,257,384,511,512,1023,1024,1025};
    for(int t=0;t<1300;t++){
        int n=variants[t%26];setup(n,t);
        size_t bytes=n*sizeof(Node);
        memcpy(initial,nodes,bytes);live=ctrl;last=0;
        auto csr=_mm_getcsr();
        if(t%3==0)_mm_setcsr(csr|0x8040);
        if(compareBox)checks::patchTail(proxyBox::site,boxDefault,5);
        stock(live.b);
        if(compareBox)checks::patchTail(proxyBox::site,boxCurrent,5);
        memcpy(reference,nodes,bytes);expected=live;
        const int saved=last;memcpy(baseline,trace,saved*sizeof(Call));
        memcpy(nodes,initial,bytes);live=ctrl;last=0;
        auto hook=bridge<Sync>(proxy::sites[t%3]);
        hook(live.b);
        _mm_setcsr(csr);
        if(memcmp(reference,nodes,bytes)){
            for(size_t i=0;i<bytes;i++)if(((u8*)reference)[i]!=((u8*)nodes)[i]){
                printf("mismatch t=%d n=%d node=%zu byte=%zu\n",t,n,i/176,i%176);break;
            }
            abort();
        }
        assert(!memcmp(expected.b,live.b,sizeof live.b)&&saved==last&&!memcmp(trace,baseline,saved*sizeof(Call)));
    }
    if(production){puts("PASS production 1300 proxy trials incl. native finish, simulated world");return;}
    assert(proxy::fast&&proxy::slow&&proxy::octets);
    printf("PASS 1300 native proxy trials: %u fast, %u original, %u worker runs, matrices, callbacks and group AABB identical\n",
      proxy::fast,proxy::slow,proxy::assisted.load());
    timed=true;
    if(compareBox)checks::patchTail(proxyBox::site,boxDefault,5);
    auto work=proxy::aux.work;
    for(int n:{8,12,20,36,64,256,512,1024}){
        setup(n,1);
        int loops=std::max(16,65536/n);
        auto hook=bridge<Sync>(proxy::sites[0]);
        char name[128];
        proxy::aux.work=nullptr;
        snprintf(name,sizeof name,"proxy %d nodes x %d incl. native finish, mock world",n,loops);
        checks::bench(name,[&](int opt){
            auto fn=opt?hook:stock;
            for(int j=0;j<loops;j++)fn(ctrl.b);
        });
        snprintf(name,sizeof name,"ProxyWide 041 vs 050: %d nodes x %d, same finish",n,loops);
        checks::bench(name,[&](int opt){
            proxy::wideEnabled=opt;
            for(int j=0;j<loops;j++)hook(ctrl.b);
        });
        proxy::wideEnabled=true;
        if(n>=256){
            snprintf(name,sizeof name,"proxy %d nodes x %d SIMD vs worker",n,loops);
            checks::bench(name,[&](int opt){
                proxy::aux.work=opt?work:nullptr;
                for(int j=0;j<loops;j++)hook(ctrl.b);
            });
        }
    }
    if(compareBox)checks::patchTail(proxyBox::site,boxCurrent,5);
    CloseThreadpoolWork(work);proxy::aux.work=nullptr;
}
}
