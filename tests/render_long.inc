// Offline regression against the installed adapter, using real WARP resources.
static unsigned expectedSlots;
static void longDraw(Path path){
    assert(path==Kernel);
    const char* source=R"CS(
struct Item {uint4 a,b;};
StructuredBuffer<Item> inputData : register(t5);
RWStructuredBuffer<Item> result : register(u0);
[numthreads(64,1,1)]
void main(uint3 i:SV_DispatchThreadID){
    uint n,s;inputData.GetDimensions(n,s);
    if(i.x<n&&s==32)result[i.x]=inputData[i.x];
}
)CS";
    auto blob=compile(source,"main","cs_5_0");
    ID3D11ComputeShader* cs=nullptr;
    require(gfx.dev->CreateComputeShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&cs));
    blob->Release();
    std::vector<unsigned> recent;
    unsigned elements=0;
    for(unsigned i=0;i<128;++i){
        const unsigned width=expectedSlots==32?32:16;
        unsigned n=i<64?17+i%width:17+(i-64)%(width+1);
        std::vector<u8> bytes(n*32,u8(i+1));
        bytes.back()^=u8(n);bytes.front()^=u8(173);
        auto hit=recent.begin();
        while(hit!=recent.end()&&*hit!=n)++hit;
        bool miss=hit==recent.end();
        if(!miss){recent.erase(hit);elements-=n;}
        recent.insert(recent.begin(),n);elements+=n;
        while(recent.size()>expectedSlots||elements>65536){elements-=recent.back();recent.pop_back();}
        auto before=factoryAllocations;
        auto h=from(path,3,n,bytes);
        assert(pooled(h)&&inspect(h,gfx.dev,32,n));
        assert(factoryAllocations-before==(miss?2u:0u));
        auto srv=get<ID3D11ShaderResourceView*>(h.payload,8);
        D3D11_BUFFER_DESC d{};
        d.ByteWidth=n*32;d.StructureByteStride=32;d.Usage=D3D11_USAGE_DEFAULT;
        d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;d.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
        ID3D11Buffer* output=nullptr;
        ID3D11UnorderedAccessView* uav=nullptr;
        require(gfx.dev->CreateBuffer(&d,nullptr,&output));
        require(gfx.dev->CreateUnorderedAccessView(output,nullptr,&uav));
        gfx.dc->CSSetShader(cs,nullptr,0);
        gfx.dc->CSSetShaderResources(5,1,&srv);
        gfx.dc->CSSetUnorderedAccessViews(0,1,&uav,nullptr);
        gfx.dc->Dispatch((n+63)/64,1,1);
        gfx.dc->ClearState();
        capture(output,bytes);
        uav->Release();output->Release();release(h);
        assert(allocations==int(2*recent.size()));
    }
    cs->Release();
}
static void longLifetime(unsigned limit){
    expectedSlots=limit;
    task=longDraw;
    view(gfx.dc);invoke(Kernel);clean();
    verifyAll();
    task=probeInput;
    // Byte pressure, multi-eviction and exact LRU vs an independent model.
    view(gfx.dc);
    std::vector<unsigned> recent;
    unsigned elements=0;
    u32 seed=27182;
    for(unsigned i=0;i<2250;++i){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        unsigned n=i<40?16384-i%4:i<80?16384-i%5:
                   i%71<16?17+i%16:i%71<21?16384-i%5:
                   i%29?17+seed%(limit+6):17+seed%16368;
        auto hit=recent.begin();
        while(hit!=recent.end()&&*hit!=n)++hit;
        bool miss=hit==recent.end();
        if(!miss){recent.erase(hit);elements-=n;}
        recent.insert(recent.begin(),n);elements+=n;
        while(recent.size()>limit||elements>65536){elements-=recent.back();recent.pop_back();}
        auto before=factoryAllocations;
        issue(n);
        assert(factoryAllocations-before==(miss?2u:0u));
        assert(allocations==int(recent.size()*2));
    }
    clean();
    auto fillLong=[&](){
        view(gfx.dc);
        for(unsigned n=17;n<17+limit;++n)issue(n);
        assert(allocations==int(2*limit));
    };
    fillLong();
    set(systemData+0x68,world+1);view(gfx.dc);assert(!allocations);
    fillLong();
    set(systemData+0xce0,DWORD(4));view(gfx.dc);assert(!allocations);
    fillLong();
    for(unsigned i=0;i<180;++i)view(gfx.dc);
    assert(!allocations);
    fillLong();
    Graphics alt{};alt.open();
    set(base+rendererRva+0x80,alt.dev);view(alt.dc);assert(!allocations);
    set(base+rendererRva+0x80,gfx.dev);view(gfx.dc);
    alt.close();
    // Verify an uncacheable native success leaves all live entries untouched.
    // Deliberately supply the wrong expected device to the local Store copy.
    Graphics wrong{};wrong.open();
    static Store temp{};
    temp.device=gfx.dev;temp.context=gfx.dc;
    unsigned saved=fx::longSlots;fx::longSlots=limit;
    Record rec{};
    std::vector<u8> b(64*32,5);
    auto take=[&](unsigned n,bool keep){
        Handle h{};using Init=void(*)(Handle*);
        Init(base+initRva)(&h);
        assert(temp.acquire(h,3,n,b.data(),Kernel,rec)&&pooled(h)==keep);
        release(h);
    };
    for(unsigned n=17;n<17+limit;n++)take(n,true);
    auto clk=temp.clock;
    temp.device=wrong.dev;take(60,false);
    assert(temp.clock==clk&&allocations==int(2*limit));
    temp.device=gfx.dev;
    auto before=factoryAllocations;
    for(unsigned n=17;n<17+limit;n++)take(n,true);
    assert(factoryAllocations==before);
    temp.invalidate();fx::longSlots=saved;wrong.close();
    assert(!allocations);
    set(systemData+0x68,world);set(systemData+0xce0,DWORD(5));
    clean();
    printf("PASS long input %u slots: 128 queued shader readbacks, 2250 exact LRU decisions, byte budget, device/world/clock/idle, rejected ownership\n",limit);
}
