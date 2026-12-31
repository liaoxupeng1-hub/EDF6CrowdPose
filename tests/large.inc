namespace liveTest {
using Pose=enemyPose::Fn;
struct alignas(32) Skeleton {
    u8 head[192],root[64],bones[272*1025];
};
static Skeleton scene,copy;
static void seed(Skeleton& s,int n,int t){
    static std::mt19937 gen(415);
    auto fill=[&](u8* m){
        for(int j=0;j<64;j+=4){
            float f=(int(gen()%8193)-4096)*.00018f;
            put(m,j,f);
            if(t%17==0)put(m,j,u32(gen()));
            if(t%19==0&&j%12==0)put(m,j,-0.f);
        }
    };
    memset(s.head,0,sizeof s.head);fill(s.root);
    put(s.head,16,s.bones);put(s.head,32,u64(n));
    for(int i=0;i<n;i++){
        auto b=s.bones+i*272;
        b[8]=(t%5==0)?u8(gen()%3):1;
        int parent=i==0?0:t%7==0?i-1:t%7==1?i/3:t%7==2?0:t%7==3?int(gen()%n):int(gen()%i);
        put(b,16,parent);fill(b+112);fill(b+176);
    }
    int first=n==1||t%11==0?-1:1;
    put(s.bones,20,first);put(s.bones,32,t%3==0?n/2+1:-1);
}
static void checkPose(bool production,bool timing=false){
    auto stockFn=Pose(base+0x1100b90);
    unsigned csr=_mm_getcsr();
    for(int t=1;t<=2100;t++){
        int counts[]={1,2,6,9,13,20,28,33,64,72,97,126,256,1024,1025};
        int n=counts[t%15];seed(scene,n,t);
        auto size=offsetof(Skeleton,bones)+n*272;
        memcpy(&copy,&scene,size);put(copy.head,16,copy.bones);
        auto fn=bridge<Pose>(enemyPose::sites[t%3]);
        assert(fn!=stockFn);
        unsigned mode=(csr&~0xe07fu)|unsigned(t%4)*0x2000u|((t%3==0)?0x8040u:0);
        _mm_setcsr(mode);stockFn(copy.head,t%9?copy.root:copy.bones+176);
        unsigned flags=_mm_getcsr();
        _mm_setcsr(mode);fn(scene.head,t%9?scene.root:scene.bones+176);
        assert(flags==_mm_getcsr());_mm_setcsr(csr);
        put(copy.head,16,scene.bones);
        assert(!memcmp(&scene,&copy,size));
    }
    if(!production){
        assert(enemyPose::visits&&enemyPose::reused);
        printf("PASS EnemyPose %llu bones, %llu sibling parent reuses\n",enemyPose::visits,enemyPose::reused);
    }
    puts("PASS EnemyPose 2100 native skeletons, all three entries, inactive, limit, chain, self, NaN, rounding, flags");
    if(!timing)return;
    for(int n:{12,20,36,64,128}){
        for(int t:{2,7,8}){
            seed(scene,n,t);auto fn=bridge<Pose>(enemyPose::sites[0]);char title[124];
            snprintf(title,sizeof title,"EnemyPose %d bones, %s",n,t==2?"siblings":t==7?"chain":"tree");
            checks::bench(title,[&](int newer){
                auto f=newer?fn:stockFn;
                for(int j=0;j<262144/n;j++)f(scene.head,scene.root);
            });
        }
    }
}
static void coverage(){
    for(auto threads:{1,2,4,7,15,32,64,128,129}){
        for(int n=0;n<=8196;n++){
            auto a=ranges::plan<ranges::anim>(n,threads);
            auto b=ranges::plan<ranges::scene>(n,threads);
            assert(a.units==b.units && a.units<=n && a.units>=n/4);
            if(n<256||threads==1||threads==129)assert(a.units==n);
            if(a.units<n)assert(a.units>=16*(threads+1));
        }
    }
    puts("PASS CrowdJobs size and worker thresholds 0..8196, 9 thread counts");
}
static void wideCheck(){
    alignas(32) proxy::Snapshot src[64];
    proxy::Input in[64];proxy::Matrix ref[64],out[64];
    std::mt19937 gen(5419);
    for(int k=0;k<6000;k++){
        int n=8+gen()%57;
        for(int i=0;i<n;i++){
            for(float* f:{src[i].local.v,src[i].world.v})for(int j=0;j<16;j++){
                f[j]=(int(gen()%10001)-5000)*0.00034f;
                if(k%17==0)f[j]*=1.e28f;
                if(k%19==0&&j%3==0)f[j]=-0.f;
            }
            in[i]={src[i].local.v,src[i].world.v};
        }
        if(k%7==0)memset(&src[n/2],0,sizeof(src[0]));
        if(k%23==0)src[gen()%n].local.v[2]=NAN;
        auto mode=_mm_getcsr();if(k%3==0)_mm_setcsr(mode|0x8040);
        bool a=proxy::compute(in,ref,n),b=proxy::eight::run(in,out,n);
        _mm_setcsr(mode);
        assert(a==b && (!a||!memcmp(ref,out,n*sizeof(proxy::Matrix))));
    }
    puts("PASS ProxyWide vs 0.4.1, 6000 batches including invalid axes, overflow and non-multiple tails");
}
}
