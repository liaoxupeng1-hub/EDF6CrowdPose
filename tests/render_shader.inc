// Test shaders, linked only into render.exe. Write observations to the
// queue and read back after other draws update the same buffer. The game
// receives no shaders or shader bytecode from the production DLL.
static ID3DBlob* compile(const char* source,const char* entry,const char* profile){
    ID3DBlob *blob=nullptr,*errors=nullptr;
    auto hr=D3DCompile(source,strlen(source),nullptr,nullptr,nullptr,entry,profile,D3DCOMPILE_ENABLE_STRICTNESS,0,&blob,&errors);
    if(errors){printf("%s\n",static_cast<const char*>(errors->GetBufferPointer()));errors->Release();}
    require(hr);
    return blob;
}
static bool cacheExpected;
static void shaderInput(Path path){
    assert(path==Kernel);
    const char* src=R"CS(
struct Record {uint4 first; uint4 second;};
StructuredBuffer<Record> list : register(t5);
RWStructuredBuffer<Record> outData : register(u0);
[numthreads(1,1,1)]
void main(uint3 thread : SV_DispatchThreadID){ outData[thread.x]=list[thread.x]; }
)CS";
    auto blob=compile(src,"main","cs_5_0");
    ID3D11ComputeShader* cs=nullptr;
    require(gfx.dev->CreateComputeShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&cs));
    blob->Release();
    D3D11_BUFFER_DESC d{};
    constexpr unsigned n=5;
    d.ByteWidth=n*32;d.StructureByteStride=32;d.Usage=D3D11_USAGE_DEFAULT;
    d.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;d.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    ID3D11Buffer* output=nullptr;
    require(gfx.dev->CreateBuffer(&d,nullptr,&output));
    ID3D11UnorderedAccessView* uav=nullptr;
    require(gfx.dev->CreateUnorderedAccessView(output,nullptr,&uav));
    gfx.dc->CSSetShader(cs,nullptr,0);
    gfx.dc->CSSetUnorderedAccessViews(0,1,&uav,nullptr);
    ID3D11Buffer* hot[16]{};
    std::vector<u8> data(n*32,0xe7);
    for(unsigned j=0;j<96;j++){
        unsigned slot=j%16;
        data.back()=u8(slot);
        data.front()=u8((j/32)+1);
        auto h=from(Kernel,3,n,data);
        auto id=get<ID3D11Buffer*>(h.payload,0);
        if(!sampling){
            assert(pooled(h));
            if(j<16){
                if(j)assert((id!=hot[0])==cacheExpected);
                hot[j]=id;
                id->AddRef();
            }else assert(id==hot[slot]);
        }
        auto view=get<ID3D11ShaderResourceView*>(h.payload,8);
        gfx.dc->CSSetShaderResources(5,1,&view);
        gfx.dc->Dispatch(n,1,1);
        view=nullptr;
        gfx.dc->CSSetShaderResources(5,1,&view);
        capture(output,data);
        release(h);
    }
    for(auto p:hot)if(p)p->Release();
    gfx.dc->ClearState();
    output->Release();uav->Release();cs->Release();
}
static void pixels(Path path){
    assert(path!=Kernel);
    const char* src=R"PS(
struct A{uint4 a,b,c,d;};
struct B{uint4 a,b,c;};
StructuredBuffer<A> x : register(t0);
StructuredBuffer<B> y : register(t1);
StructuredBuffer<uint4> z : register(t2);
float4 vert(uint id : SV_VertexID):SV_POSITION {
    return float4(id==2?3:-1,id==1?3:-1,0,1);
}
uint4 pixel(float4 position:SV_POSITION):SV_TARGET {
    uint i=uint(position.x);
    return x[i].d ^ y[i].c ^ z[i];
}
)PS";
    auto vb=compile(src,"vert","vs_5_0");
    auto pb=compile(src,"pixel","ps_5_0");
    ID3D11VertexShader* vs=nullptr;ID3D11PixelShader* ps=nullptr;
    require(gfx.dev->CreateVertexShader(vb->GetBufferPointer(),vb->GetBufferSize(),nullptr,&vs));
    require(gfx.dev->CreatePixelShader(pb->GetBufferPointer(),pb->GetBufferSize(),nullptr,&ps));
    vb->Release();pb->Release();
    constexpr unsigned n=13;
    D3D11_TEXTURE2D_DESC d{};
    d.Width=n;d.Height=1;d.MipLevels=1;d.ArraySize=1;d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_R32G32B32A32_UINT;d.BindFlags=D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D* target=nullptr;
    require(gfx.dev->CreateTexture2D(&d,nullptr,&target));
    ID3D11RenderTargetView* rt=nullptr;
    require(gfx.dev->CreateRenderTargetView(target,nullptr,&rt));
    gfx.dc->OMSetRenderTargets(1,&rt,nullptr);
    D3D11_VIEWPORT vp{0,0,float(n),1,0,1};
    gfx.dc->RSSetViewports(1,&vp);
    gfx.dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    gfx.dc->VSSetShader(vs,nullptr,0);gfx.dc->PSSetShader(ps,nullptr,0);
    constexpr unsigned draws=27;
    ID3D11Texture2D* savedPixels[draws]{};
    u8 expected[draws][16*n]{};
    d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    for(unsigned j=0;j<draws;j++){
        Handle inputs[3];
        ID3D11ShaderResourceView* srvs[3]{};
        for(unsigned k=0;k<3;k++){
            const unsigned stride=bytesPerItem[k];
            std::vector<u8> data(stride*n);
            for(unsigned i=0;i<data.size();i++)data[i]=u8(i*7+j*31+k*19+path);
            for(unsigned b=0;b<n*16;b++)
                expected[j][b]^=data[(b/16+1)*stride-16+(b%16)];
            inputs[k]=from(path,k,n,data);
            srvs[k]=get<ID3D11ShaderResourceView*>(inputs[k].payload,8);
        }
        gfx.dc->PSSetShaderResources(0,3,srvs);
        gfx.dc->Draw(3,0);
        ID3D11ShaderResourceView* empty[3]{};
        gfx.dc->PSSetShaderResources(0,3,empty);
        require(gfx.dev->CreateTexture2D(&d,nullptr,&savedPixels[j]));
        gfx.dc->CopyResource(savedPixels[j],target);
        for(auto& h:inputs)release(h);
    }
    gfx.dc->ClearState();
    for(unsigned j=0;j<draws;j++){
        D3D11_MAPPED_SUBRESOURCE map{};
        require(gfx.dc->Map(savedPixels[j],0,D3D11_MAP_READ,0,&map));
        assert(!memcmp(map.pData,expected[j],n*16));
        gfx.dc->Unmap(savedPixels[j],0);savedPixels[j]->Release();
    }
    rt->Release();target->Release();vs->Release();ps->Release();
}
static void shaders(){
    view(gfx.dc);
    task=shaderInput;invoke(Kernel);
    verifyAll();
    task=pixels;
    for(auto p:{Quad,Ring,Distortion})invoke(p);
    clean();
    puts("PASS WARP t5: 96 dispatches, changed first/last byte + wrap; 81 draws, 1053 exact RGBA32_UINT pixels");
}
