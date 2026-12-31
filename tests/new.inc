namespace checks {
using namespace crowd;
static u8 transform[64];
static int submits;
static void umbra(ptr object,const void* m){
    assert(object==transform);
    ++submits;memcpy(transform,m,64);
}
static void imports(){
    put(base,0x17556f8,&WaitForSingleObject);
    put(base,0x17557c0,&SetEvent);
    put(base,0x17557c8,&ResetEvent);
    put(base,0x17567d0,&umbra);
    auto crt=GetModuleHandleW(L"ucrtbase.dll");assert(crt);
    put(base,0x1756400,GetProcAddress(crt,"cosf"));
    put(base,0x1756408,GetProcAddress(crt,"sinf"));
    put(base,0x1756438,GetProcAddress(crt,"sqrtf"));
}
template<class F> static void bench(const char* title,F run){
    double values[2][9]{};
    for(int t=0;t<9;t++)for(int i=0;i<2;i++){
        int variant=(i+t)%2;
        auto start=std::chrono::steady_clock::now();
        run(variant);
        values[variant][t]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    }
    for(auto& series:values)std::sort(series,series+9);
    printf("Synthetic %s median ms native %.4f plugin %.4f\n",title,values[0][4],values[1][4]);
}
static void boxes(){
    alignas(16) u8 original[224]{},test[224]{},matrix[64];
    std::mt19937 g(75);
    auto fn=bridge<Submit>(still);
    put(original,16,transform);
    for(int i=0;i<10000;i++){
        put(original,200,u32(i/4));
        if(!(i%4))for(int j=0;j<16;j++)put(original,112+4*j,float(int(g()%4096)-2048)*.001f);
        if(i%20==0)memset(original+112,0,16);
        if(i%40==0)put(original,128,1.e7f);
        if(i%64==3)put(original,160,75.f);
        memcpy(test,original,224);
        Submit(base+0x11b30c0)(original,original+112);
        memcpy(matrix,transform,64);
        memset(test+80,0xab,16);memset(test+100,0xcd,4);
        fn(test,test+112);
        assert(!memcmp(test,original,224)&&!memcmp(matrix,transform,64));
    }
    assert(submits==20000);
    alignas(32) static u8 many[1024][224];
    for(unsigned i=0;i<1024;i++){
        auto box=many[i];
        put(box,16,transform);put(box,200,i);
        for(int j=0;j<4;j++)put(box,112+j*20,1.f);
        put(box,160,float(i));
    }
    for(int motion:{0,1,2})bench(motion==2?"A basis changing 1024x128":motion?"A moving 1024x128":"A still 1024x128",[&](int opt){
        auto apply=opt?fn:Submit(base+0x11b30c0);
        for(int r=0;r<128;r++)for(auto& box:many){
            put(box,164,float(motion*r));
            if(motion==2)put(box,116,float(r)*.001f);
            apply(box,box+112);
        }
    });
    puts("PASS A: 10000 full box states, unchanged Umbra inputs/count including moved and degenerate matrices");
}
static void patchTail(u32 at,const u8* data,size_t len){
    DWORD old,temp;
    assert(VirtualProtect(base+at,len,PAGE_READWRITE,&old));
    memcpy(base+at,data,len);
    assert(VirtualProtect(base+at,len,old,&temp));
    assert(FlushInstructionCache(process,base+at,len));
}
extern "C" int radiusRun(ptr pc,ptr position,ptr center,float radius);
extern "C" __m128 pairRun(ptr pc,float angle);
asm(".text\nradiusRun:\npush %r15\nsub $80,%rsp\nmovaps %xmm7,64(%rsp)\n"
    "mov %rdx,%rax\nmov %r8,%r15\nmovaps %xmm3,%xmm7\ncall *%rcx\n"
    "movaps 64(%rsp),%xmm7\nadd $80,%rsp\npop %r15\nret\n"
    "pairRun:\nsub $72,%rsp\nmovaps %xmm7,32(%rsp)\nmovaps %xmm12,48(%rsp)\n"
    "movaps %xmm1,%xmm0\ncall *%rcx\nmovaps 32(%rsp),%xmm7\nmovaps 48(%rsp),%xmm12\nadd $72,%rsp\nret\n");
static void ranges(bool after){
    // Enter at 2C8B3D with game alignment: this fragment has no prologue.
    // Mirror its bytes in a private executable fixture, return SETA after COMISS.
    auto page=(u8*)VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    assert(page);
    const u8 pre[]={0x48,0x83,0xec,0x48};
    const u8 tail[]={0x0f,0x97,0xc0,0x0f,0xb6,0xc0,0x48,0x83,0xc4,0x48,0xc3};
    memcpy(page,pre,sizeof pre);
    memcpy(page+4,base+0x2c8b3d,93);
    memcpy(page+97,tail,sizeof tail);
    DWORD old;assert(VirtualProtect(page,4096,PAGE_EXECUTE_READ,&old));
    assert(FlushInstructionCache(process,page,4096));
    static bool expected[50000];
    std::mt19937 g(193);
    alignas(16) float a[4],b[4];
    for(int i=0;i<50000;i++){
        for(int j=0;j<4;j++){a[j]=float(int(g()%4096)-2048)*.125f;b[j]=float(int(g()%4096)-2048)*.125f;}
        float radius=float(g()%500);
        if(i%5==0){a[0]=b[0]+radius;a[1]=b[1];a[2]=b[2];}
        if(i%89==0)a[0]=NAN;
        bool hit=radiusRun(page,a,b,radius)!=0;
        if(i%5==0||i%89==0)assert(!hit);
        if(after)assert(expected[i]==hit);
        else expected[i]=hit;
    }
    static u8* stockPage;
    if(!after)stockPage=page;
    else{
        a[0]=8.f;
        bench("B pickup distance 2M",[&](int opt){
            for(int i=0;i<2000000;++i)radiusRun(opt?page:stockPage,a,b,float(i%500));
        });
        assert(VirtualFree(page,0,MEM_RELEASE)&&VirtualFree(stockPage,0,MEM_RELEASE));
    }
    if(after)puts("PASS B: 50000 native vs installed pickup tests with equality, W variation and NaN");
}
static void angles(){
    const u8 home[]={0x48,0x83,0xec,0x28};
    patchTail(rotate-4,home,sizeof home);
    const u8 tail[]={0x41,0x0f,0x14,0xfc,0x0f,0x28,0xc7,0x48,0x83,0xc4,0x28,0xc3};
    patchTail(rotate+20,tail,sizeof tail);
    auto q=bridge<void(*)(float*,float)>(spin);
    float a[4],b[4];
    assert(!lookup(1.f));
    HANDLE thread=CreateThread(nullptr,0,init,nullptr,0,nullptr);
    assert(thread && WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);CloseHandle(thread);
    assert(ready.load());
    for(int i=0;i<10010;i++){
        float angle=i<10000?(i*get<float>(base,0x1c3698c))*get<float>(base,0x1c369c4):-float(i);
        assert(bool(lookup(angle))==(i<10000));
        reinterpret_cast<void(*)(float*,float)>(base+0x64690)(a,angle);
        q(b,angle);
        assert(!memcmp(a,b,16));
        __m128 t=pairRun(base+rotate-4,angle);
        assert(t[0]==MathFn(base+0x12da8b8)(angle) && t[1]==MathFn(base+0x12da8b2)(angle));
    }
    bench("C two rotations 100k",[&](int opt){
        float total=0;
        auto quat=opt?q:reinterpret_cast<void(*)(float*,float)>(base+0x64690);
        for(unsigned i=0;i<100000;i++){
            float ang=lut[(i*433u)%10000].angle;
            quat(a,ang);
            float t=lut[(i*1697u)%10000].angle;
            if(opt){auto v=pairRun(base+rotate-4,t);total+=v[0]+v[1];}
            else total+=MathFn(base+0x12da8b8)(t)+MathFn(base+0x12da8b2)(t);
            total+=a[1];
        }
        assert(std::isfinite(total));
    });
    puts("PASS C: all 10000 engine angles, quaternion and patched register pair, 10 off-grid fallbacks");
}
struct Record {ptr *table;volatile LONG visits; DWORD tid;u8 pad[112];};
static_assert(sizeof(Record)==128);
static void doJob(Record* row){
    InterlockedIncrement(&row->visits);row->tid=GetCurrentThreadId();
    for(int j=0;j<12;j++)_mm_pause();
}
static void exercise(bool grouped=true,bool production=false){
    constexpr int nc=7;
    alignas(16) u8 pool[64]{},workers[nc][80]{};
    ptr pairs[nc*2]{},table[]={nullptr,(ptr)doJob};
    put(pool,8,pairs);put(pool,24,u64(nc));
    std::vector<std::thread> threads;
    for(int i=0;i<nc;i++){
        auto w=workers[i];pairs[i*2+1]=w;
        put(w,24,pool+32);
        put(w,40,CreateEventW(nullptr,FALSE,FALSE,nullptr));
        put(w,48,CreateEventW(nullptr,TRUE,FALSE,nullptr));
        w[56]=1;
        threads.emplace_back([w]{Sync(base+0x662e0)(w);});
        assert(WaitForSingleObject(get<HANDLE>(w,48),3000)==WAIT_OBJECT_0);
    }
    std::vector<Record> records(4096);
    unsigned caller=0,worker=0;
    for(unsigned k=0;k<160;k++){
        int n=k%4==0?63:4096-int(k%11);
        for(auto &r:records){r.table=table;r.visits=0;r.tid=0;}
        auto dispatchFn=bridge<Publish>(queues[k%15].at);
        auto before=_mm_getcsr();
        dispatchFn(pool,Job(base+0x118fc00),records.data(),n);
        assert(before==_mm_getcsr());
        assert(get<int>(pool,40)==(grouped?ranges::plan<ranges::scene>(n,nc).units:n));
        Sync(base+0x65f10)(pool);
        for(int i=0;i<4096;i++){
            assert(records[i].visits==(i<n));
            if(i<n){
                if(records[i].tid==GetCurrentThreadId()){assert(n>=64);++caller;}
                else ++worker;
            }
        }
    }
    // Run the remaining animation entry with a stand-in for the per-object function.
    u8 shim[14];
    jump(shim,(ptr)doJob);
    patchTail(0x1165b40,shim,14);
    ptr anim[8192]{};
    for(int j=0;j<4096;j++)anim[2*j]=&records[j];
    auto channel=bridge<Publish>(queues[15].at);
    for(int n:{63,255,256,257,511,512,1023,1024,1025,1026,1027,2049,4095,4096}){
        for(auto &r:records)r.visits=0;
        channel(pool,Job(base+0x116f610),anim,n);
        assert(get<int>(pool,40)==(grouped?ranges::plan<ranges::anim>(n,nc).units:n));
        Sync(base+0x65f10)(pool);
        for(int j=0;j<4096;j++)assert(records[j].visits==(j<n));
    }
    puts("PASS native animation range, 14 batches, tails and neighboring records");
    if(!production)for(bool isAnim:{true,false})for(int n:{256,512,1024,4096}){
        char name[120];snprintf(name,sizeof name,"CrowdJobs 041 vs 050 %s %d x 24 (7 workers)",isAnim?"anim":"scene",n);
        bench(name,[&](int opt){
            auto fn=opt?bridge<Publish>(queues[isAnim?15:0].at):crowd::dispatch;
            for(int k=0;k<24;k++){
                fn(pool,Job(base+(isAnim?0x116f610:0x118fc00)),isAnim?(ptr)anim:(ptr)records.data(),n);
                Sync(base+0x65f10)(pool);
            }
        });
    }
    for(auto &w:workers){w[56]=0;SetEvent(get<HANDLE>(w,40));}
    for(auto &t:threads)t.join();
    for(auto &w:workers){CloseHandle(get<HANDLE>(w,40));CloseHandle(get<HANDLE>(w,48));}
    assert(caller&&worker);
    printf("PASS native dispatch + 7 native worker loops + join with synthetic records: caller %u worker %u, exactly once\n",caller,worker);
}
}
