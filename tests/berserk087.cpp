// Private, inert client image with synthetic E602 actors. Preserve the whole
// 343DE0 -> 53EA50 -> 317B20 dispatcher, the listener, root pose and finish.
// Only unrelated action, world and mode-2 endpoints are substituted.
#define wmain oldMain
#include "test.cpp"
#undef wmain
#include "stage083.inc"
#include <cstddef>
namespace bt {
namespace f=proxyTest;
using Action=void(*)(u8*,u8*);
constexpr u32 outer=0x343e06,pose=0x317b88,body=0x317b9e;
constexpr u32 sites[]={outer,pose,body};
constexpr u32 tables[]={0x17ada78,0x17ae088,0x17ae968,0x17aed50,0x17af200,0x17af9f8};
struct alignas(64) Rig {
    u8 actor[0xd80],controller[0xdc0];
    u8 part[65][192],bind[65][80],bone[65][272],node[65][176],body[65][288];
    u8* ref[65];ptr first,entry[2],item[2];
};
static_assert(offsetof(Rig,controller)==0xd80);
static Rig units[320],before[3],expected[3];
static std::mt19937 gen(870317);
static u8 armBytes[2][3][5];
static ptr listenerMethods[2],readers[17];
alignas(16) static u8 tick[80],otherTick[80],identity[64];
enum Change {noop,retable,invalidTable,replace,clear,foreignActor,nestedRoot,nestedFinish,sameActor,mode4,triple};
static Change change;
static unsigned nested;
static bool watch;
static unsigned comparisons,innerCalls,callbacks;
static int stock[3];
static Action full;
static void switchArm(int arm){
    for(unsigned i=0;i<3;i++){
        if(memcmp(armBytes[arm][i],base+sites[i],5))checks::patchTail(sites[i],armBytes[arm][i],5);
    }
}
static void generate(Rig& a,int n,int active,int mode,int index,bool world=true){
    assert(n>=1&&n<=65&&index>=0&&index<6&&active<=n);
    memset(&a,0,sizeof a);
    put(a.actor,0,base+tables[index]);
    put(a.actor,0x950,a.bone[0]);put(a.bone[0],0x14,-1);
    memcpy(a.actor+0x860,identity,64);
    auto c=a.controller;
    put(c,0xc0,f::scene.b);put(c,0x78,a.part);put(c,0x88,u64(n));
    put(c,0x178,world?f::world.b:(u8*)nullptr);put(c,0x1b0,&a.first);
    put(c,0xe0,&a.entry);put(c,0xf0,u64(1));
    a.item[0]=listenerMethods;a.item[1]=&a;a.entry[1]=&a.item;
    a.first=a.node[0];
    auto val=[](){return (int(gen()%2001)-1000)*.00375f;};
    for(int i=0;i<n;i++){
        auto p=a.part[i],b=a.bind[i],v=a.bone[i],d=a.node[i],s=a.body[i];
        put(p,8,b);put(p,0xb0,d);put(p,0x50,s);put(p,0x9c,i==n-1?mode:1);
        p[0xa4]=((i+1)*active/n!=i*active/n);
        a.ref[i]=v;put(b,64,a.ref+i);
        for(int j=0;j<16;j++){
            put(b,j*4,val());put(v,176+j*4,val());put(d,96+j*4,val());
        }
        put(d,0,i+1<n?ptr(a.node[i+1]):ptr(&a.first));put(d,16,s);
        d[160]=p[0xa4];put(s,0x100,f::scene.b);put(s,0xf0,i);
        for(int j=0;j<8;j++)put(d,32+4*j,val());
    }
}
static void submit(ptr self,int id,ptr m,ptr xyz,int flag){
    f::submit(self,id,m,xyz,flag);
    if(f::timed)return;
    auto& which=stock[nested];
    if(watch&&which<0){
        ptr stack[40]{};auto n=CaptureStackBackTrace(0,40,stack,nullptr);assert(n>1);
        which=std::find(stack,stack+n,base+0x6edc58)!=stack+n;
    }
    if(!nested&&!id&&change==nestedFinish){
        auto& a=units[0];
        put(a.node[0],0,a.node[2]);put(a.node[2],96,3.25f);
        nested=true;full(units[1].actor,otherTick);nested=false;++innerCalls;
    }
}
static void onReverse(ptr* entry){
    if(f::timed)return;
    auto& a=*static_cast<Rig*>(entry[1]);
    ++callbacks;f::note(6,int(&a==units+1));
    if(nested==1&&change==triple){
        nested=2;full(units[2].actor,otherTick);nested=1;++innerCalls;return;
    }
    if(nested)return;
    switch(change){
        case retable:put(a.actor,0,base+tables[5]);break;
        case invalidTable:put(a.actor,0,base+0x17ad518);break;
        case replace:put(a.bind[0],48,5.5f);put(a.actor,0x890,-7.25f);put(a.controller,0x88,u64(33));break;
        case clear:put(a.controller,0x88,u64(0));break;
        case mode4:put(a.part[0],0x9c,4);break;
        case nestedRoot:case triple:case foreignActor:case sameActor:
            nested=true;
            if(change==nestedRoot||change==triple)full(units[1].actor,otherTick);
            else bridge<Sync>(body)(change==sameActor?a.controller:units[1].controller);
            nested=false;++innerCalls;break;
        default:break;
    }
}
static void enter(u8* actor,u8* t){
    if(f::timed)return;
    assert(actor==units[nested].actor&&t==(nested?otherTick:tick));
    f::note(7,int(nested));
}
static void done(ptr){}
static int empty(){return 0;}
static int yes(){return 1;}
static ptr readBody(){return identity;}
static void prepare(){
    f::owner=GetCurrentThreadId();full=Action(base+0x343de0);
    for(int i=0;i<4;i++)put(identity,20*i,1.f);
    listenerMethods[1]=(ptr)onReverse;readers[16]=(ptr)readBody;
    f::replace(0x54be40,(ptr)enter);f::replace(0x6c7700,(ptr)done);
    f::replace(0x6dd700,(ptr)empty);f::replace(0x6f0610,(ptr)done);
    f::replace(0x116bbe0,(ptr)empty);f::replace(0x347100,(ptr)done);f::replace(0x7a8a20,(ptr)yes);
    f::replace(0x11b0940,(ptr)f::activate);f::replace(0x11b1710,(ptr)f::deactivate);
    f::replace(0xda08e0,(ptr)f::bounds);f::replace(0x11b1300,(ptr)f::velocity);
    f::replace(0x11b0ab0,(ptr)f::rigid);
    put(f::scene.b,88,f::world.b);put(f::world.b,24,f::slots);f::slots[17]=(ptr)submit;
    put(f::world.b,32,readers);
}
static int compare(Change how=noop,unsigned csr=0x1f80,bool inspect=false){
    auto& a=units[0];const bool extra=how==nestedRoot||how==nestedFinish||how==foreignActor||how==triple;
    if(extra)generate(units[1],49,49,1,2);
    if(how==triple)generate(units[2],47,47,1,3);
    watch=inspect;change=how;
    unsigned len=(1u+extra+(how==triple))*sizeof(Rig),reference=0;int n=0;
    memcpy(before,units,len);
    for(int arm=0;arm<2;arm++){
        switchArm(arm);memcpy(units,before,len);
        f::last=0;stock[0]=stock[1]=stock[2]=-1;
        _mm_setcsr(csr);full(a.actor,tick);
        auto flags=_mm_getcsr();_mm_setcsr(0x1f80);
        if(!arm){
            reference=flags;memcpy(expected,units,len);n=f::last;
            memcpy(f::baseline,f::trace,n*sizeof(f::Call));
            if(inspect)assert(stock[0]==1);
        }else{
            if(flags!=reference||memcmp(units,expected,len)||n!=f::last||memcmp(f::baseline,f::trace,n*sizeof(f::Call))){
                fprintf(stderr,"case %u flags %x/%x writes %d/%d\n",comparisons,reference,flags,n,f::last);abort();
            }
        }
        if(inspect&&(extra||how==sameActor))assert(stock[1]==1);
        if(inspect&&how==triple)assert(stock[2]==1);
    }
    watch=false;change=noop;++comparisons;
    return stock[0];
}

static void boundaries(){
    auto& a=units[0];f::timed=false;
    constexpr int fast=0;
    for(int i=0;i<6;i++){
        generate(a,45,45,1,i);assert(compare(noop,0x1f80,true)==fast);
        // The same actor entering outside the selected caller must be stock.
        watch=true;stock[0]=-1;f::last=0;
        Action(base+0x53ea50)(a.actor,tick);assert(stock[0]==1);watch=false;
        for(u32 vt:{0x17ac4b8u,0x17ad518u,0x17afee0u,0x17cdf28u,0x17aba40u}){
            put(a.actor,0,base+vt);assert(compare(noop,0x1f80,true)==1);
        }
    }
    for(auto how:{retable,invalidTable,replace,mode4,foreignActor,nestedRoot,sameActor,nestedFinish,triple}){
        generate(a,47,47,1,1);int path=compare(how,0x1f80,true);
        if(how==retable||how==invalidTable||how==mode4)assert(path==1);
    }
    generate(a,45,45,1,1);compare(clear);assert(stock[0]==-1);
    generate(a,45,45,1,1);put(tick,4,1);
    auto cb=callbacks;compare();assert(cb==callbacks);
    put(a.controller,0xc8,2);assert(compare(noop,0x1f80,true)==fast);
    put(tick,4,0);
    for(int n:{3,4,32,33,45,47,49,64,65}){
        generate(a,n,n,1,3);
        assert(compare(noop,0x1f80,true)==(n>=4&&n<=64?fast:1));
    }
    unsigned overlap=0;
    for(int n:{45,47,49,64})for(int lag=1;lag<n;lag++)for(int k=0;k<2;k++){
        generate(a,n,n,1,lag%6);auto addr=k?uintptr_t(a.bind[lag])-96:uintptr_t(a.bone[lag])+80;
        put(a.part[0],0xb0,addr);assert(compare(noop,0x1f80,true)==1);++overlap;
    }
    printf("PASS six derived tables, five exclusions, shared caller, table changes, listener, three-deep nesting and finish, gates, 64-slot limit and %u overlaps\n",overlap);
}
static void edges(){
    auto& a=units[0];
    for(int n:{3,4,16,32,33,45,47,49,64,65})for(int less:{0,3,11})for(int w:{0,1})
    for(int kind=0;kind<15;kind++)for(int iter=0;iter<4;iter++){
        generate(a,n,std::max(1,n-less),kind==1?2:1,(kind+iter)%6,w!=0);
        switch(kind){
            case 2:put(a.part[n-1],0x9c,4);put(a.controller,0xc8,1);break;
            case 3:put(a.part[n-1],0x9c,3);break;
            case 4:put(a.part[0],0xb0,a.bone[n-1]+80);a.part[0][0xa4]=1;break;
            case 5:put(a.part[0],0xb0,uintptr_t(a.bind[n-1])-96);a.part[0][0xa4]=1;break;
            case 6:for(int j=1;j<n;j+=2)put(a.part[j],0xb0,a.node[j-1]);break;
            case 7:for(int j=1;j<n;j+=2)a.ref[j]=a.ref[j-1];break;
            case 8:put(a.bind[n-1],0,0x7fc12345u);break;
            case 9:memset(a.bind[n-1],0,16);break;
            case 10:put(a.actor,0,base+0x17ac4b8);break;
            case 11:put(a.bind[n-1],0,1u);break;
            case 12:put(a.bone[n-1],180,0x7f800000u);break;
            case 13:put(a.part[n-1],0x9c,0);break;
            case 14:for(int j=0;j<n;j++)a.part[j][0xa4]=0;break;
        }
        compare(noop,0x1f80u|(iter<<13)|((kind%4&1)<<6)|((kind%4&2)<<14));
    }
    for(int k=0;k<96;k++){
        generate(a,45+2*(k%3),45+2*(k%3),1,k%6);compare(nestedFinish);
    }
    assert(innerCalls==204);
    for(int k=0;k<4096;k++){
        const int n=45+2*(k%3);
        generate(a,n,4+gen()%(n-3),1,k%6);
        auto r=k%2?a.bind[gen()%n]:a.bone[gen()%n]+176;
        put(r,4*(gen()%16),u32(gen()));
        compare(noop,0x1f80u|((gen()&3)<<13)|((gen()&1)<<15)|((gen()&1)<<6)|(gen()&0x3f));
    }
    printf("PASS %u full dispatch pairs. Actor bytes, MXCSR, mode 2/4 and callback traces, %u nested calls.\n",comparisons,innerCalls);
}
static void speed(int rounds){
    f::timed=true;
    for(int num:{1,96,320})for(int n:{45,47,49})for(int kind=0;kind<6;kind++){
        int active=kind==0||kind==5?n:16;
        int mode=kind==2?2:kind==3?4:1;
        for(int i=0;i<num;i++){
            auto& a=units[i];generate(a,n,active,mode,i%6);
            if(kind==4)for(int j=0;j<n;j++)if(!a.part[j][0xa4])put(a.part[j],0x9c,4);
            if(kind==5)put(a.actor,0,base+0x17ad518);
        }
        int reps=std::max(1,60000/(num*n));
        for(int t=-2;t<rounds;t++){
            double ns[2];
            for(int j=0;j<2;j++){
                int arm=j^(t&1);switchArm(arm);
                for(int i=0;i<num;i++)full(units[i].actor,tick);
                auto start=std::chrono::steady_clock::now();
                for(int k=0;k<reps;k++)for(int i=0;i<num;i++)full(units[i].actor,tick);
                ns[arm]=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/(reps*num);
            }
            if(t>=0)printf("%d,%d,%d,%d,%d,%d,%.3f,%.3f\n",num,n,active,mode,kind,t,ns[0],ns[1]);
        }
    }
    switchArm(1);
}
static void observed(){
    f::timed=true;
    for(int i=0;i<6;i++)generate(units[i],45+2*(i%3),16,1,i);
    for(int i=0;i<196608;i++){
        auto& r=units[i%6];const int n=45+2*(i%3);
        put(r.part[n-1],0x9c,(i/6)%4==0?2:1);
        full(r.actor,tick);
    }
    Sleep(5070);
    for(int i=0;i<1024;i++)full(units[i%6].actor,tick);
    puts("PASS probe dispatch, all six target actors and late mode changes");
}
}
int wmain(int argc,wchar_t**argv){
    assert(argc==4);project83::image(argv[1]);using namespace bt;
    assert(proxy::valid());
    for(unsigned i=0;i<3;i++){
        assert(base[sites[i]]==0xe8);memcpy(armBytes[0][i],base+sites[i],5);
    }
    assert(bridge<Sync>(body)==Sync(base+0x6ed800));
    std::array<u8,1170> code;memcpy(code.data(),base+0x6ed800,code.size());
    const int rounds=_wtoi(argv[3]);
    assert(rounds>=-1);
    assert(project83::plugin(argv[2])==0x900090000ULL);
    assert(!memcmp(code.data(),base+0x6ed800,code.size()));
    for(unsigned i=0;i<3;i++){
        memcpy(armBytes[1][i],base+sites[i],5);
        const bool changed=memcmp(armBytes[0][i],armBytes[1][i],5)!=0;
        assert(changed==(rounds!=0&&(i!=1||rounds<0)));
    }
    if(!rounds){puts("PASS disabled leaves all three native calls intact");return 0;}
    project83::pin();prepare();
    if(rounds==-1)observed();
    else{boundaries();edges();speed(rounds);}
    assert(!memcmp(code.data(),base+0x6ed800,code.size()));
    return 0;
}
