// End-to-end check of the installed DLL via the same WARP fixture.
static bool probing;
static bool fallbackProbe,checkFour,extended;
static void checkShadow(){
    LongShadow only{};
    // Four independent bounded MRU lists. Compare each predicted capacity
    // change with actual full-list decisions after hits, clears and rollover.
    std::vector<unsigned> lru[4];
    unsigned sum[4]{};
    u32 seed=0x389f334b;
    auto next=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return unsigned(seed);};
    for(int j=0;j<160000;++j){
        if(!(next()%503)){
            only.clear();
            for(int i=0;i<4;++i){sum[i]=0;lru[i].clear();}
        }
        if(!(j%173))only.resetWindow();
        unsigned n=17+next()%(j%11?35:maximum-16);
        unsigned old=lru[0].size()==4?lru[0].back():0;
        unsigned misses=0;
        for(int i=0;i<4;++i){
            auto& v=lru[i];
            auto p=v.begin();
            while(p!=v.end()&&*p!=n)++p;
            if(p==v.end()){++misses;sum[i]+=n;}
            else v.erase(p);
            v.insert(v.begin(),n);
            while(v.size()>(4u<<i)||sum[i]>4*maximum){sum[i]-=v.back();v.pop_back();}
        }
        if(misses){
            unsigned rank=misses-1;
            auto count=only.ranks[rank],bytes=only.bytes[rank];
            only.add(n,old);
            assert(only.ranks[rank]==count+1&&only.bytes[rank]==bytes+32*n);
        }
        assert(only.total==sum[3]&&only.count+lru[0].size()==lru[3].size());
        for(unsigned i=0;i<only.count;++i)assert(only.tail[i]==lru[3][4+i]);
    }
    puts("PASS ComputeProbe: 160000 randomized lengths vs 4 independent byte-limited LRU lists");
}
static long logSize(){
    FILE* f=fopen("build/smoke.log","rb");
    assert(f&&!fseek(f,0,SEEK_END));
    long n=ftell(f);assert(n>=0);fclose(f);return n;
}
static std::string readSince(long offset){
    FILE* f=fopen("build/smoke.log","rb");
    assert(f&&!fseek(f,offset,SEEK_SET));
    std::string out;
    for(int c;(c=fgetc(f))!=EOF;)out+=char(c);
    fclose(f);
    return out;
}
static unsigned lengthWanted;
static void probeInput(Path path){
    assert(path==Kernel);
    static std::vector<u8> bytes;
    bytes.resize(32*lengthWanted);
    ++bytes[0];
    auto h=from(path,3,lengthWanted,bytes);
    assert(pooled(h));
    release(h);
}
static void issue(unsigned n){
    lengthWanted=n;invoke(Kernel);
}
static void probeLoad(){
    checkShadow();
    task=probeInput;
    long mark=logSize();
    for(int i=0;i<600;++i){
        view(gfx.dc);
        for(int j=0;j<8;++j){
            auto n=17+(i*8+j)%6;
            issue(n);issue(n);
        }
        assert(allocations==(fallbackProbe?8:12));
    }
    view(gfx.dc);
    issue(17);
    clean();
    auto text=readSince(mark);
    auto has=[&](const char* key){return text.find(key)!=text.npos;};
    if(fallbackProbe){
        assert(has("FXCOUNT path=compute views=600 calls=9600 new=4800 upload=4800 same=0 pass=0 ref=0"));
        assert(has("FXPROBE views=600 new=4800 update=4800 resets=0 ranks=4794,0,0,6\r\n"));
        assert(has("FXPOOL views=600 slots=4 promoted=0 miss4=4800 up="));
        assert(has("FXPROBE views=1 new=1 update=0 resets=1 ranks=1,0,0,0\r\n"));
    }else{
        assert(has("FXCOUNT path=compute views=600 calls=9600 new=6 upload=9594 same=0 pass=0 ref=0"));
        assert(has("FXPROBE views=600 new=6 update=9594 resets=0 ranks=4794,0,0,6\r\n"));
        assert(has(extended?"FXPOOL views=600 slots=32 promoted=4794 miss4=4800 up=":"FXPOOL views=600 slots=16 promoted=4794 miss4=4800 up="));
        assert(has("FXPROBE views=1 new=0 update=1 resets=1 ranks=1,0,0,0\r\n"));
    }
    assert(has("FXBYTES views=600 ranks=2991456,0,0,3744\r\n"));
    assert(!has("FXDISPATCH ")&&!has("FXTIME "));
    for(auto key:{fallbackProbe?"FXCPU views=600 kind=new band=large input=":"FXCPU views=600 kind=promote band=large input=","FXCPU views=600 kind=update band=large input="}){
        auto pos=text.find(key);
        u64 n,b,t,m,c,total;
        assert(pos!=text.npos&&sscanf(text.c_str()+pos+strlen(key),"%llu,%llu,%llu dispatch=%llu,%llu,%llu",&n,&b,&t,&m,&c,&total)==6);
        assert(n&&n==m&&b==c&&b>=17*32*n&&b<=22*32*n&&n<480&&total>=t&&total>0);
    }
    mark=logSize();
    for(auto width:{12,24,33,5}){
        view(gfx.dc);
        for(int j=0;j<4*width;++j)issue((width==5?16380:17)+j%width);
        clean();
    }
    view(gfx.dc);
    for(int j=0;j<6;++j)issue(17+j);
    for(int i=0;i<180;++i)view(gfx.dc);
    assert(!allocations);
    for(int j=0;j<6;++j)issue(17+j);
    clean();
    text=readSince(mark);
    assert(has(fallbackProbe?"FXPROBE views=1 new=48 update=0 resets=1 ranks=0,36,0,12\r\n":"FXPROBE views=1 new=12 update=36 resets=1 ranks=0,36,0,12\r\n"));
    assert(has(extended?"FXPROBE views=1 new=24 update=72 resets=1 ranks=0,0,72,24\r\n":"FXPROBE views=1 new=96 update=0 resets=1 ranks=0,0,72,24\r\n"));
    assert(has("FXPROBE views=1 new=132 update=0 resets=1 ranks=0,0,0,132\r\n"));
    assert(has("FXPROBE views=1 new=20 update=0 resets=1 ranks=0,0,0,20\r\n"));
    assert(has("FXPROBE views=181 new=12 update=0 resets=2 ranks=0,0,0,12\r\n"));
    mark=logSize();
    view(gfx.dc);
    for(unsigned i=0;i<2040;++i)issue(17+i%(extended?33:17));
    clean();
    text=readSince(mark);
    assert(has(extended?"FXPROBE views=1 new=2040 update=0 resets=1 ranks=0,0,0,2040":"FXPROBE views=1 new=2040 update=0 resets=1 ranks=0,0,2023,17"));
    assert(has("FXCPU views=1 kind=new band=large input=")&&has("FXPEAK views=1 kind=new input_ns="));
    printf("PASS ComputeProbe WARP: %u live slots, 8/16/32 model, 2 MiB, CPU samples, 600-view continuity and idle/world resets\n",fallbackProbe?4u:extended?32u:16u);
}
