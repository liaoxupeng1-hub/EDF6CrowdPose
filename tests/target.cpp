// Isolated tests for the registry and the production DLL. The engine's lock,
// full walk, visitor, relation table and target-selection entry run natively.
#define wmain smokeMain
#include "test.cpp"
#undef wmain
namespace stepTest {
using namespace targets;
struct alignas(16) Entity{u8 bytes[0x560]{};};
struct Node{Node* left;Node* parent;Node* right;u8 color,nil;u8 padding[6];u8* value;};
static_assert(offsetof(Node,value)==32&&offsetof(Node,nil)==25);
static constexpr int limit=4100;
static Node nodes[limit],head;
static Entity items[limit],self;
static u8 sys[0x1000],manager[0x80],rows[56*4],scene[0x100];
static int hostility[4]={0,2,0,0};
static std::mt19937 rand32(915);
static int shuffled[limit];
static Pass openPass,closePass;
static Find lookup;
static Node* tree(Node* top,int l,int r){
    if(l>=r)return &head;
    int m=(l+r)/2;
    auto x=&nodes[shuffled[m]];
    x->parent=top;x->nil=0;x->value=items[m].bytes;
    x->left=tree(x,l,m);x->right=tree(x,m+1,r);
    return x;
}
static void configure(int n){
    for(int i=0;i<n;i++){
        shuffled[i]=i;
        auto p=items[i].bytes;
        for(int k=0;k<3;k++)put(p,0x90+4*k,float(int(rand32()%3000)-1500));
        put(p,0x47c,float(rand32()%50+10)/20);
        put(p,0x39c,int(0));p[0x2e8]=0;p[0x380]=0;
    }
    std::shuffle(shuffled,shuffled+n,rand32);
    head.nil=1;head.parent=tree(&head,0,n);
    head.left=n?&nodes[shuffled[0]]:&head;
    head.right=n?&nodes[shuffled[n-1]]:&head;
    put(rows,56,&head);put(rows,64,u64(n));
}
static void query(int i){
    alignas(16) u8 a[64]{},b[64]{};
    put(a,0,base+0x17c2948);put(a,0x28,self.bytes);put(a,0x20,FLT_MAX);
    a[0x38]=i%2;put(a,0x10,float(i%21));
    memcpy(b,a,64);
    unsigned prev=_mm_getcsr();Find(base+0x5e0f20)(manager,0,a);
    unsigned r=_mm_getcsr();_mm_setcsr(prev);lookup(manager,0,b);
    assert(_mm_getcsr()==r);_mm_setcsr(prev);
    assert(!memcmp(a,b,64));
}
static void run(){
    // GetModuleHandle EDF.dll supplied by test mapping. Native routines
    // dereference this registry and use its real CRITICAL_SECTION.
    auto cs=reinterpret_cast<CRITICAL_SECTION*>(manager+8);InitializeCriticalSection(cs);
    put(manager,0x38,rows);put(manager,0x48,u64(4));put(rows,0x18,hostility);put(rows,0x28,u64(4));
    put(sys,0x68,scene);put(sys,0xce0,1u);
    auto t=manager+0;auto system=sys+0;
    checks::patchTail(ant::table,reinterpret_cast<u8*>(&t),8);
    checks::patchTail(ant::systemPtr,reinterpret_cast<u8*>(&system),8);
    openPass=bridge<Pass>(beginSite);closePass=bridge<Pass>(endSite);
    lookup=bridge<Find>(findSite);
    assert(lookup!=Find(base+0x5e0f20));
    configure(63);query(1);
    openPass(scene);
    for(int n:{0,1,31,32,33,57,64,147,511,1024,2048,4096,4097}){
        configure(n);
        for(int j=0;j<192;j++){
            if(n){
                auto p=items[rand32()%n].bytes;
                switch(j%9){
                  case 0:p[0x2e8]^=1;break;
                  case 1:p[0x380]^=128;break;
                  case 2:put(p,0x90,float(j));break;
                  case 3:put(p,0x47c,float(j%5));break;
                  case 4:put(p,0x39c,int(j%4));break;
                  case 5:std::swap(nodes[shuffled[rand32()%n]].value,nodes[shuffled[rand32()%n]].value);break;
                  case 6:hostility[1]=1;break;
                  case 7:hostility[1]=2;break;
                  case 8:if(j%27==8)configure(n);break;
                }
            }
            query(j);
        }
    }
    configure(48);
    for(int i=0;i<48;i++)memset(items[i].bytes+0x90,0,16);
    query(0);
    // Same-size replacement of an interior subtree, plus a leaf in
    // PAGE_NOACCESS after removal. No stale descendant may be read.
    Node* orig=&nodes[shuffled[0]];
    Node* temp=(Node*)VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    assert(temp);*temp=*orig;head.left=temp;orig->parent->left=temp;query(0);query(0);
    head.left=orig;orig->parent->left=orig;
    DWORD old;assert(VirtualProtect(temp,4096,PAGE_NOACCESS,&old));query(0);
    assert(VirtualFree(temp,0,MEM_RELEASE));
    openPass(scene);query(2);closePass(scene);
    std::thread foreign([]{query(27);});foreign.join();
    put(sys,0xce0,2u);query(0);closePass(scene);query(1);
    openPass(scene);query(1);query(2);closePass(scene);
    puts("PASS StepTargets 2496 native full walks plus ties, nested pass, mixed weights, moves, deaths, relations, same-size replacement, inaccessible removed leaf and worker fallback");
    using Search=u8*(*)(u8*);
    auto search=Search(base+0x54c4b0);
    openPass(scene);assert(search(self.bytes)==items[0].bytes);
    items[0].bytes[0x2e8]=1;assert(search(self.bytes)==items[1].bytes);
    closePass(scene);
    for(int n:{32,64,128,256,1024,2400,4096}){
        configure(n);
        char name[100];snprintf(name,sizeof name,"StepTargets %d entries x 32 queries per step",n);
        checks::bench(name,[&](int opt){
            if(opt)openPass(scene);
            for(int j=0;j<32;j++){
                put(self.bytes,0x90,float(j));self.bytes[0x4a0]=j%2;
                assert(search(self.bytes));
            }
            if(opt)closePass(scene);
        });
    }
    DeleteCriticalSection(cs);
}
}
int wmain(int argc,wchar_t** argv){
    assert(argc==2);setvbuf(stdout,nullptr,_IONBF,0);process=GetCurrentProcess();
    assert(loadImage((u8*)LoadLibraryExW(argv[1],nullptr,DONT_RESOLVE_DLL_REFERENCES)));
    DWORD prot,tmp;assert(VirtualProtect(base+0x1755000,0x2000,PAGE_READWRITE,&prot));
    put(base,0x1755870,&EnterCriticalSection);put(base,0x17555d0,&LeaveCriticalSection);
    assert(VirtualProtect(base+0x1755000,0x2000,prot,&tmp));
    auto lib=LoadLibraryW(L"build\\smoke.dll");assert(lib);
    auto sym=GetProcAddress(lib,"EML6_Load");decltype(&EML6_Load) load;memcpy(&load,&sym,8);
    PluginInfo info{};assert(load&&load(&info));
    stepTest::run();return 0;
}
