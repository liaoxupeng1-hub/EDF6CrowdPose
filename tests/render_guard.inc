// All game-image mutations below live exclusively in the private test process.
static void bypass(Path path){
    std::vector<u8> data(path==Kernel?32:64,0x0b);
    auto temp=from(path,path==Kernel?3:0,1,data);
    assert(!pooled(temp));
    release(temp);
}
static void fill(Path path){
    assert(path==Kernel);
    std::vector<u8> data(32,19);
    auto h=from(path,3,1,data);assert(pooled(h));release(h);
}
static void recursive(Path path){
    assert(path==Quad);
    task=bypass;invoke(Kernel);
    std::vector<u8> data(64,12);
    auto h=from(Quad,0,1,data);assert(pooled(h));release(h);
    // Wrong family, wrong stride and oversize input must not enter a bank.
    bypass(Kernel);bypass(Ring);
    auto create=getCreator(Quad,0);
    Handle unused{};
    reinterpret_cast<void(*)(Handle*)>(base+initRva)(&unused);
    assert(!create(&unused,base+rendererRva,64,0,data.data()));
    assert(unused.empty());
    release(unused);
    auto noData=obtain(create,64,1,nullptr);
    assert(!pooled(noData));release(noData);
    auto existing=obtain(Create(base+makeRva),64,1,data.data());
    assert(!pooled(existing));
    assert(create(&existing,base+rendererRva,64,1,data.data()));
    assert(!pooled(existing));release(existing);
    auto wrong=obtain(getCreator(Quad,0),32,2,data.data());
    assert(!pooled(wrong));release(wrong);
    std::vector<u8> big(64*(maximum+1),0x7b);
    auto large=from(Quad,0,maximum+1,big);
    assert(!pooled(large));release(large);
}
static void lifecycle(){
    int resident=allocations;
    assert(!resident);
    task=bypass;
    invoke(Kernel);
    ID3D11DeviceContext* deferred=nullptr;
    require(gfx.dev->CreateDeferredContext(0,&deferred));
    view(deferred);invoke(Quad);invoke(Kernel);
    view(gfx.dc);
    u8 different[48]{};
    set(different+8,deferred);
    invoke(Quad,different);
    deferred->Release();
    assert(!allocations);
    task=recursive;
    invoke(Quad);
    assert(allocations==2);
    set(systemData+0x68,world+1);
    view(gfx.dc);assert(!allocations);
    task=fill;invoke(Kernel);
    set(systemData+0xce0,DWORD(1));
    assert(allocations==2);
    view(gfx.dc);assert(!allocations);
    invoke(Kernel);assert(allocations==2);
    for(int i=0;i<180;i++)view(gfx.dc);
    assert(!allocations);
    invoke(Kernel);
    set(systemData+0x68,ptr(nullptr));
    view(gfx.dc);assert(!allocations);
    task=bypass;invoke(Kernel);
    set(systemData+0x68,world);
    view(gfx.dc);
    // Foreign thread gets no render ticket, even with this exact context.
    std::thread other([]{
        set(base+rendererRva+0x2928,GetCurrentThreadId());
        invoke(Kernel);
    });
    other.join();
    set(base+rendererRva+0x2928,GetCurrentThreadId());
    assert(!allocations);
    task=fill;invoke(Kernel);
    Graphics second{};
    second.open();
    assert(second.dev!=gfx.dev&&allocations==2);
    set(base+rendererRva+0x80,second.dev);
    view(second.dc);assert(!allocations);
    invoke(Kernel);assert(allocations==2);
    set(base+rendererRva+0x80,gfx.dev);
    view(gfx.dc);
    assert(!allocations);
    second.close();
    puts("PASS actual D3D11 device swap, deferred context, wrong family/stride, oversize, recursion, thread isolation, view/clock reset, idle release");
    // Simulate a later load, without running a third-party plugin.
    task=[](Path path){
        for(unsigned n=17;n<33;++n){
            std::vector<u8> data(n*32,3);
            auto h=from(path,3,n,data);assert(pooled(h));release(h);
        }
    };
    invoke(Kernel);
    assert(allocations==32 && LoadLibraryW(L"build\\ref\\EfsBufferPool.dll"));
    for(int i=0;i<121;i++)view(gfx.dc);
    assert(!allocations);
    task=bypass;invoke(Kernel);invoke(Quad);clean();
    puts("PASS late external EfsBufferPool name detected, pool released, native calls retained");
}
static void compareLoad(){
    task=[](Path path){
        unsigned s=path==Kernel?3u:unsigned(path);
        static unsigned cursor;
        for(unsigned j=0;j<(path==Kernel?1u:8u);++j){
            unsigned i=path==Kernel?cursor++%8:j;
            unsigned n=(i&1)?22:3;
            std::vector<u8> data(n*bytesPerItem[s],u8(i));
            Handle h=from(path,s,n,data);
            release(h);
        }
    };
    for(unsigned i=0;i<602;++i){
        view(gfx.dc);
        for(auto p:{Quad,Ring,Distortion})invoke(p);
        for(int j=0;j<8;j++)invoke(Kernel);
    }
    clean();
    puts("PASS Test INI, mixed reference and accelerated paths, no outstanding owners");
}
static void injection(){
    assert(commonOK()&&drawOK()&&computeOK());
    assert(install(true,true));
    for(auto c:common){
        u8 x=base[c.r];
        patch(c.r,u8(x^1));
        assert(!installPools(true,true,true,false)&&installedSites(false,false));
        patch(c.r,x);
    }
    for(auto& f:families){
        for(auto r:f.buffer){
            u8 x=base[r];patch(r,u8(x^1));assert(!drawOK());patch(r,x);
        }
        u8 x=base[f.slot];patch(f.slot,u8(x^1));assert(!drawOK());patch(f.slot,x);
    }
    for(u32 r:{kernelCall,temporary,0x16af67UL,0x16b340UL,0x16b1b1UL}){
        u8 x=base[r];patch(r,u8(x^1));assert(!computeOK());patch(r,x);
    }
    for(fail=1;fail<=15;fail++){
        assert(!installPools(true,true,true,false));
        assert(installedSites(false,false)&&commonOK()&&drawOK()&&computeOK()&&!verify());
    }
    fail=-1;
    assert(installPools(true,true,true,false)&&installedSites(true,true));
    puts("PASS 15 FX transaction rollback points, shared signatures, 9 calls, 3 slots, input/output lifetime, previous pose installation preserved");
}
