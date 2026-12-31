namespace areaTest {
struct Ref {void* vptr;int owners,weak;};
struct Pair {void* target;Ref* control;};
struct alignas(16) Part {int fields[12];};
struct alignas(16) Damage {u8 fields[112];uintptr_t tag;Part* parts;u64 capacity,used;};
struct Entry {Pair target;Damage data;};
struct Queue {u64 tag;Entry* data;u64 capacity,used;};
static_assert(sizeof(Entry)==160&&offsetof(Damage,parts)==120&&sizeof(Queue)==32);
using Push=void(*)(Queue*,const Pair*,const Damage*);
static CRITICAL_SECTION cs;
static void enter(ptr){EnterCriticalSection(&cs);}
static void leave(ptr){LeaveCriticalSection(&cs);}
static void imports(){
    InitializeCriticalSection(&cs);
    put(base,0x1755870,enter);put(base,0x17555d0,leave);
    put(base,0x1756300,&malloc);put(base,0x17562d0,&free);
    put(base,0x1756068,&memset);put(base,0x1756058,&memcpy);put(base,0x1756060,&memmove);
}
// Preserve the actual game's CALL and return PC. The fixture supplies a local
// queue and local weak reference at the same caller offsets. Its critical
// section functions use a separate real lock for both paths.
extern "C" void invokeArea(Queue*,const Pair*,const Damage*,void*);
asm(".text\ninvokeArea:\nsubq $232,%rsp\nmovq %rcx,64(%rsp)\n"
    "movups (%rcx),%xmm0\nmovups 16(%rcx),%xmm1\nmovups (%rdx),%xmm2\n"
    "movaps %xmm0,144(%rsp)\nmovaps %xmm1,160(%rsp)\nmovups %xmm2,88(%rsp)\n"
    "leaq finishArea(%rip),%rax\nmovq %rax,40(%rsp)\n"
    "leaq 144(%rsp),%rcx\nleaq 88(%rsp),%rdx\njmp *%r9\n"
    "finishArea:\nmovq 64(%rsp),%rcx\nmovaps 144(%rsp),%xmm0\nmovaps 160(%rsp),%xmm1\n"
    "movups %xmm0,(%rcx)\nmovups %xmm1,16(%rcx)\naddq $232,%rsp\nret\n");
static void release(Queue& q){
    for(u64 i=0;i<q.used;i++){
        auto &x=q.data[i];
        if(x.target.control)--x.target.control->weak;
        auto p=(void*)x.data.parts;
        if(x.data.capacity*48>=4096)p=((void**)p)[-1];
        free(p);
    }
    if(q.data)free(q.capacity*160>=4096 ? ((void**)q.data)[-1] : q.data);
    q={};
}
static void feed(Queue& q,Pair key,Damage& d,bool opt){
    if(opt)invokeArea(&q,&key,&d,base+impact::ret-5);
    else Push(base+0x541ff0)(&q,&key,&d);
}
static void same(const Queue& a,const Queue& b){
    assert(a.used==b.used && a.capacity==b.capacity);
    for(size_t k=0;k<a.used;k++){
        const auto &x=a.data[k],&y=b.data[k];
        assert(!memcmp(&x.target,&y.target,16));
        auto &p=x.data,&q=y.data;
        for(auto [pos,n]:{std::pair{0,4},{16,24},{48,50},{100,8}})
            assert(!memcmp(p.fields+pos,q.fields+pos,n));
        assert(p.used==q.used&&p.capacity==q.capacity);
        assert(!p.used||!memcmp(p.parts,q.parts,p.used*48));
    }
}
static u8 original[23];
static void remember(){memcpy(original,base+impact::gate,23);}
static void run(bool production=false){
    // Empty, short, exact multiples and all tails. Later duplicate matches
    // must never replace the first one.
    Entry rows[65]{};
    auto p=reinterpret_cast<u8*>(rows);
    for(int n=0;n<=65;++n)for(int i=0;i<=n;++i){
        for(int k=0;k<n;++k)rows[k].target.target=(k==i||k==i+3)?rows:nullptr;
        assert(impact::ordered(p,n,rows)==p+i*160);
    }
    puts("PASS ordered explosion queue 2211 hit, miss, duplicate and tail cases");
    u8 modified[23]; memcpy(modified,base+impact::gate,23);
    assert(memcmp(original,modified,23));
    const u8 resume[]={0xff,0x64,0x24,0x28};
    checks::patchTail(impact::ret,resume,sizeof resume);
    std::mt19937 gen(7843);
    Ref refs[1050]{};
    Part part[3]{};
    Damage d{};d.parts=part;d.capacity=3;d.used=1;
    Queue left{},right{};
    for(int round=0;round<50;round++){
        for(auto &r:refs)r={nullptr,1,2};
        for(int j=0;j<300;++j){
            int id=gen()%110;
            Pair key{refs+id,refs+id};
            if(j%21==20)refs[id].owners=0;
            if(j%29==28)key.control=refs+950;
            if(j%37==36)key.target=nullptr;
            if(j%53==52)key={};
            d.used=1+gen()%3;
            for(auto &p:part){p.fields[8]=gen()%10;p.fields[0]=j;}
            put(d.fields,0,gen());put(d.fields,32,gen());put(d.fields,48,gen());
            feed(left,key,d,false);feed(right,key,d,true);
            if(j%23==0)same(left,right);
        }
        same(left,right);release(left);release(right);
        for(auto &r:refs)assert(r.weak==2&&(r.owners==0||r.owners==1));
    }
    if(!production)assert(impact::skipped>0);
    // Same fixture with the pristine instruction block restored, rather
    // than using the fallback path as the only comparison.
    for(auto &r:refs)r={nullptr,1,2};
    d.used=1;
    for(int path=0;path<2;path++){
        checks::patchTail(impact::gate,path?modified:original,23);
        auto& q=path?right:left;
        for(int j=0;j<2048;++j){
            int id=j%512;
            part[0].fields[8]=(j/512)%3;
            part[0].fields[0]=j; // repeated part must keep original data
            feed(q,{refs+id,refs+id},d,true);
        }
    }
    same(left,right);
    assert(left.used==512);
    for(int i=0;i<512;i++){
        auto& row=right.data[i];
        assert(row.target.target==refs+i&&row.data.used==3);
        for(int j=0;j<3;j++)assert(row.data.parts[j].fields[0]==i+j*512);
    }
    release(left);release(right);
    for(auto& r:refs)assert(r.owners==1&&r.weak==2);
    puts("PASS pristine vs installed explosion queue 512 targets, 2048 events, first occurrence and part order");
    if(production)puts("PASS production queue 15000 inputs, order, merge and reference counts");else
    printf("PASS explosion queue 15000 inputs, stable order, merged parts, expired and alias references; %llu filtered comparisons\n",impact::skipped);
    for(auto &r:refs)r={nullptr,1,2};
    d.used=1;
    // Identical native caller for both paths. Revert only the private
    // 23-byte fixture region between trials, outside measured time.
    for(int inputs:{8,64,256,512,1024,-512}){
        int targets=abs(inputs),layers=inputs<0?4:1;
        int repeats=4096/targets;
        double elapsed[2][9]{};
        for(int t=-1;t<9;t++)for(int k=0;k<2;k++){
            int opt=(t+k+2)%2;
            checks::patchTail(impact::gate,opt?modified:original,23);
            auto start=std::chrono::steady_clock::now();
            for(int r=0;r<repeats;r++){
                Queue q{};
                for(int layer=0;layer<layers;layer++){
                    part[0].fields[8]=layer;
                    for(int i=0;i<targets;i++)feed(q,{refs+i,refs+i},d,true);
                }
                assert(q.used==unsigned(targets));
                release(q);
            }
            if(t>=0)elapsed[opt][t]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/repeats;
        }
        for(auto &series:elapsed)std::sort(series,series+9);
        printf("Synthetic AoE %d distinct targets x %d parts, ms per queue median native %.6f plugin %.6f\n",targets,layers,elapsed[0][4],elapsed[1][4]);
    }
    checks::patchTail(impact::gate,modified,23);
    DeleteCriticalSection(&cs);
}
}
