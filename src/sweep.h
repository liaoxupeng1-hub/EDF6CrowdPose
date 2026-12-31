#pragma once
#include <cmath>
#include <bit>
// Local implementation for Steam 678CCB46. Interval projections of a
// moving polygon against a transformed box. 7 axes in one AVX register.
namespace sweep {
constexpr u32 slot=0x18c2008,task=0xe820a0,call=0xeb34c6,target=0x1484c40;
struct Request {
    float from[4],step[4],basis[3][4],offset[4],epsilon[4],initial[4],shape[4],radius[4];
    int mode;
};
struct Output {float fraction,unused[3],distance,payload[11]; int present;};
static_assert(offsetof(Output,present)==64 && offsetof(Request,mode)==160);
using Function=bool(*)(const float*,unsigned,const float*,unsigned,const Request*,Output*,Output*);
using Callback=uintptr_t(*)(ptr,ptr,ptr,ptr);
static DWORD tls=TLS_OUT_OF_INDEXES;
static std::atomic<bool> stopped{false};
static bool audit,exact99;
struct V {float x,y,z;};
static V diff(V u,V v){return {u.x-v.x,u.y-v.y,u.z-v.z};}
static V perp(V u,V v){return {u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};}
struct alignas(32) Memo {
    __m256 low,high,coeff[3],magnitude[3];
    float points[12],transform[20];
    unsigned size;
    unsigned checks, eligible, rebuilt, acceptedSkips, pause;
};
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
static inline __m256 vec(float x){return _mm256_set1_ps(x);}
static inline __m256 mag(__m256 x){return _mm256_andnot_ps(vec(-0.f),x);}
static inline __m256 dot(const __m256* rows,float x,float y,float z){
    return rows[0]*vec(x)+rows[1]*vec(y)+rows[2]*vec(z);
}
// Test the exact input bytes of one task's last successful projection.
// Both lengths end on their final byte, including a triangle at a page end.
// Integer bit tests keep signed zero and NaN payloads distinct. The target
// box, motion limit, extra contact and hit fraction are always fresh.
static inline bool sameInputs(const Memo& m,const float* a,unsigned n,const Request& q){
    const auto* x=(const u8*)a;
    const auto* y=(const u8*)m.points;
    const unsigned tail=n*12-32;
    auto p=_mm256_xor_ps(_mm256_loadu_ps(a),_mm256_load_ps(m.points));
    auto r=_mm256_xor_ps(_mm256_loadu_ps((const float*)(x+tail)),_mm256_loadu_ps((const float*)(y+tail)));
    const auto d=_mm256_castps_si256(_mm256_or_ps(p,r));
    if(!_mm256_testz_si256(d,d))return false;
    auto v=_mm256_xor_ps(_mm256_loadu_ps(q.from),_mm256_loadu_ps(m.transform));
    auto w=_mm256_xor_ps(_mm256_loadu_ps(q.basis[0]),_mm256_loadu_ps(m.transform+8));
    auto z=_mm256_xor_ps(_mm256_loadu_ps(q.basis[1]),_mm256_loadu_ps(m.transform+12));
    const auto k=_mm256_castps_si256(_mm256_or_ps(v,_mm256_or_ps(w,z)));
    return _mm256_testz_si256(k,k)!=0;
}
static bool prepare(Memo& m,const float* a,unsigned n,const Request& q){
    if(m.size==n && (exact99?sameInputs(m,a,n,q):(!memcmp(m.points,a,12*n) && !memcmp(m.transform,&q,80))))return true;
    ++m.rebuilt;
    m.size=0;
    V vertices[4]{};
    memcpy(vertices,a,n*12);
    for(unsigned j=0;j<n*3;j++)if(!(fabsf(a[j])<8192))return false;
    for(int j=0;j<3;j++){
        if(!(fabsf(q.from[j])<8192 && fabsf(q.step[j])<8192))return false;
        for(int k=0;k<3;k++)if(!(fabsf(q.basis[j][k])<=1.001f))return false;
    }
    V e[3]={diff(vertices[1],vertices[0]),diff(vertices[2],vertices[1]),diff(vertices[0],vertices[2])};
    V normal=perp(e[0],e[1]);
    V axes[4]={normal,perp(normal,e[0]),perp(normal,e[1]),perp(normal,e[2])};
    for(auto &v:axes){
        float scale=fabsf(v.x)+fabsf(v.y)+fabsf(v.z);
        if(scale>0.0001f && scale<1e12f)v={v.x/scale,v.y/scale,v.z/scale};
        else v={};
    }
    __m256 d[3]={
        _mm256_setr_ps(1,0,0,0,axes[0].x,axes[1].x,axes[2].x,axes[3].x),
        _mm256_setr_ps(0,1,0,0,axes[0].y,axes[1].y,axes[2].y,axes[3].y),
        _mm256_setr_ps(0,0,1,0,axes[0].z,axes[1].z,axes[2].z,axes[3].z)};
    __m256 l=vec(FLT_MAX),h=vec(-FLT_MAX);
    for(unsigned i=0;i<n;++i){
        V v=vertices[i];
        auto t=dot(d,v.x,v.y,v.z);
        l=_mm256_min_ps(l,t);h=_mm256_max_ps(h,t);
    }
    auto start=dot(d,q.from[0],q.from[1],q.from[2]);
    auto move=dot(d,q.step[0],q.step[1],q.step[2]);
    m.low=l+start+_mm256_min_ps(move,vec(0));
    m.high=h+start+_mm256_max_ps(move,vec(0));
    for(int j=0;j<3;j++){
        m.coeff[j]=dot(d,q.basis[0][j],q.basis[1][j],q.basis[2][j]);
        m.magnitude[j]=mag(m.coeff[j]);
    }
    memcpy(m.points,a,n*12);memcpy(m.transform,&q,80);m.size=n;
    return true;
}
static bool disjoint(Memo& m,const float* a,unsigned na,const float* b,unsigned nb,
                     const Request& q,float fraction,bool dual,float limit){
    if(nb!=8 || (na!=3 && na!=4) || q.mode!=256 || q.initial[0]!=0 ||
       !(fraction>=0 && fraction<=1 && fabsf(q.radius[0])<=1 &&
         q.epsilon[0]>=0 && q.epsilon[0]<=.1f) || (dual && !(fabsf(limit)<=1)))return false;
    if(!prepare(m,a,na,q))return false;
    __m128 lo=_mm_set1_ps(FLT_MAX),hi=_mm_set1_ps(-FLT_MAX),sum=_mm_setzero_ps();
    for(int i=0;i<8;i++){
        const float *p=b+3*i;
        auto point=i==7?_mm_setr_ps(p[0],p[1],p[2],0):_mm_loadu_ps(p);
        lo=_mm_min_ps(lo,point);hi=_mm_max_ps(hi,point);sum=_mm_add_ps(sum,point);
    }
    auto tr=_mm_loadu_ps(q.offset);
    lo=_mm_sub_ps(lo,tr);hi=_mm_sub_ps(hi,tr);
    auto top=_mm_max_ps(_mm_andnot_ps(_mm_set1_ps(-0.f),lo),_mm_andnot_ps(_mm_set1_ps(-0.f),hi));
    auto valid=_mm_and_ps(_mm_cmplt_ps(top,_mm_set1_ps(8192)),_mm_cmplt_ps(
        _mm_andnot_ps(_mm_set1_ps(-0.f),sum),_mm_set1_ps(FLT_MAX)));
    if((_mm_movemask_ps(valid)&7)!=7)return false;
    auto mid=_mm_mul_ps(_mm_add_ps(lo,hi),_mm_set1_ps(.5f));
    auto rad=_mm_mul_ps(_mm_sub_ps(hi,lo),_mm_set1_ps(.5f));
    auto center=dot(m.coeff,mid[0],mid[1],mid[2]);
    auto half=dot(m.magnitude,rad[0],rad[1],rad[2]);
    if(_mm256_movemask_ps(_mm256_cmp_ps(mag(center)+half,vec(16384),_CMP_LT_OQ))!=255)return false;
    const float pad=fabsf(q.radius[0])+q.epsilon[0]+.08f+(dual?fabsf(limit)+.05f:0.f);
    auto gap=_mm256_max_ps(m.low-center,center-m.high)-half;
    auto guard=vec(pad)+_mm256_setr_ps(0,0,0,0,.05f,.05f,.05f,.05f);
    return (_mm256_movemask_ps(_mm256_cmp_ps(gap,guard,_CMP_GT_OQ))&0xf7)!=0;
}
#pragma GCC pop_options
#ifdef FIXTURE
static Callback fakeTask;
static Function fakeCast;
#endif
static uintptr_t finalize(ptr a,ptr b,ptr c,ptr d){
    auto run=Callback(base+task);
#ifdef FIXTURE
    if(fakeTask)run=fakeTask;
#endif
    if(stopped.load(std::memory_order_relaxed))return run(a,b,c,d);
    struct Restore {
        ptr previous;
        ~Restore(){if(!TlsSetValue(tls,previous))stopped=true;}
    } restore{TlsGetValue(tls)};
    Memo m;
    m.size=m.checks=m.eligible=m.rebuilt=m.acceptedSkips=m.pause=0;
    if(!TlsSetValue(tls,&m))stopped=true;
    return run(a,b,c,d);
}
extern "C" bool crowdQuery(const float* a,u64 packed,const float* b,unsigned nb,const Request* q,Output* first,Output* extra){
    auto run=Function(base+target);
#ifdef FIXTURE
    if(fakeCast)run=fakeCast;
#endif
    unsigned n=unsigned(packed);
    auto *m=static_cast<Memo*>(TlsGetValue(tls));
    const float limit=std::bit_cast<float>(unsigned(packed>>32));
    if(!m || stopped.load(std::memory_order_relaxed) || nb!=8 || (n!=3 && n!=4) ||
       !a || !b || !q || !first)return run(a,n,b,nb,q,first,extra);
    // Avoid sustained projection work on cold geometry or dense contact batches.
    // Only the decision to try the filter is throttled. Never reuse a verdict.
    if(m->pause){--m->pause;return run(a,n,b,nb,q,first,extra);}
    bool apart=disjoint(*m,a,n,b,nb,*q,first->fraction,extra!=nullptr,limit);
    m->acceptedSkips+=apart;
    if(++m->eligible==64){
        if(!audit && (m->rebuilt>56 || m->acceptedSkips<8))m->pause=256;
        m->eligible=m->rebuilt=m->acceptedSkips=0;
    }
    if(!apart)return run(a,n,b,nb,q,first,extra);
    if(audit || ((m->checks++ & 127U)==0)){
        bool result=run(a,n,b,nb,q,first,extra);
        if(result || first->present || (extra && extra->present && !(extra->distance>limit))){
            if(!stopped.exchange(true))logline("CAST OFF: native contact disagrees, using original until exit");
        }
        return result;
    }
    first->present=0;
    if(extra)extra->present=0;
    return false;
}
// At this one call site EDX is the unsigned count and RSI points at the
// movement request. Leave the Win64 stack arguments and return PC intact.
extern "C" void crowdEntry();
asm(".text\n.p2align 4\ncrowdEntry:\n"
    "movl %edx,%edx\nmovl 104(%rsi),%eax\nshlq $32,%rax\naddq %rax,%rdx\njmp crowdQuery\n");
static bool validCode(){
    ptr value{};
    if(!read(base+slot,&value,8)||value!=base+task)return false;
    struct Region {unsigned a,b;u64 expected;};
    constexpr Region checks[]={{task,0xe8215c,0x37b271aec82ebf66ULL},
        {target,0x1488037,0x7de07d56e5d13963ULL},{0xeb2eb0,0xeb390f,0x57f07a4e4b84f216ULL}};
    for(auto r:checks){
        u64 hash=14695981039346656037ULL;
        u8 buf[512];
        for(unsigned i=r.a;i<r.b;){
            unsigned len=r.b-i>512?512:r.b-i;
            if(!read(base+i,buf,len))return false;
            for(unsigned j=0;j<len;++j)hash=(hash^buf[j])*1099511628211ULL;
            i+=len;
        }
        if(hash!=r.expected)return false;
    }
    return true;
}
}
