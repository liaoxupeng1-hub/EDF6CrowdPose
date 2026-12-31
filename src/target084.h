#pragma once
// HumanoidHeadControl::UpdateAttackTarget's private visitor only.
// Keep the registry walk, native angle builder, every insert and every write.
// No cached target, angle, transform, table entry or object pointer.
namespace target084 {
constexpr u32 table=0x17c38f0, visitor=0x481a40, gate=0x481a61, walk=0x48441d;
using CheckAngle=u8(*)(u8*,u8*,float,float);
using Search=void(*)(u8*,int,u8*);
struct Counts {u64 calls,passed,full,reject,locked,early;};
struct Totals {Counts c;u64 walks,ticks;};
struct Window {u64 start;u32 seed;Totals arm[2];Counts* current;bool control;};
static thread_local Window local{};
static bool optimize=false,lockEnabled=false;
// The angle builder calls the CRT for normal input. Never suppress an
// unrecognized replacement. The full caller and visitor are checked by valid().
static ptr mathEntry=nullptr;
static inline bool plainMath(){
    return mathEntry&&get<ptr>(base,0x1756450)==mathEntry&&
        get<u32>(base,0x12da90c)==0xbb3e25ffu&&get<u16>(base,0x12da910)==0x47u;
}
static bool valid(){
    return crowd::sig(visitor,618,0x24632c41)&&crowd::sig(0x481860,477,0x31a3e1ab)&&
        crowd::sig(0x484310,274,0xda8dffd9)&&crowd::sig(0x4e100,227,0xae884270)&&
        crowd::sig(0x5e0f20,368,0x42a4efa4)&&crowd::sig(0x5e2cc0,11,0x9daf04be)&&
        crowd::sig(0x1c369d4,4,0x2d813a56)&&crowd::sig(0x1c369c4,4,0xaebf3856)&&
        crowd::sig(0x1c369c0,4,0xad8203d6)&&crowd::sig(0x1c36a90,4,0x6316d931)&&
        imageRange(table,16)&&get<ptr>(base,table+8)==base+visitor;
}
// Packed squared xyz and original w, ordered scalar sum (yy + xx) + zz.
// asm keeps the fourth multiply (and its MXCSR effects) even when unused.
static inline __m128 distance2(const u8* obj,const u8* m){
    auto p=_mm_loadu_ps((const float*)(obj+0x90));
    auto o=_mm_loadu_ps((const float*)(m+0x30));
    __m128 d=p;
    asm volatile("subps %2,%0\n\tblendps $8,%1,%0\n\tmulps %0,%0":"+&x"(d):"x"(p),"x"(o));
    return _mm_add_ss(_mm_add_ss(_mm_shuffle_ps(d,d,0x55),d),_mm_shuffle_ps(d,d,0xaa));
}
static inline __m128 lane(const u8* entries,u32 i){
    return _mm_load_ss((const float*)(entries+8+i*16));
}
static inline __m128 group4(const u8* entries,u32 i){
    return _mm_movelh_ps(_mm_unpacklo_ps(lane(entries,i),lane(entries,i+1)),
                         _mm_unpacklo_ps(lane(entries,i+2),lane(entries,i+3)));
}
// In the original full-table branch the first strictly largest distance
// exceeding the new one wins. Index zero CANNOT be replaced. Thus a write
// requires some i in [1,9] with d[i] > max(d[0], new). Ties stay native.
template<bool Probe>
static inline bool keep(u8* obj,u8* m,Counts* c){
    if(get<u64>(m,0x48)!=10)return true;
    auto h=get<u8*>(m,0x50);
    if(!h||get<u64>(h,0x18)!=10||get<u64>(h,0x10)<10)return true;
    auto r=get<u8*>(h,8);
    if(!r)return true;
    // The native consumer already reads all ten records at this point.
    // After this test a possible replacement still runs the original code.
    if constexpr(Probe){if(c)++c->full;}
    auto d=distance2(obj,m),zero=lane(r,0),first=lane(r,1);
    auto a=group4(r,2),b=group4(r,6);
    auto threshold=_mm_max_ss(zero,d);
    auto v=_mm_shuffle_ps(threshold,threshold,0);
    auto gt=_mm_or_ps(_mm_cmpgt_ps(a,v),_mm_cmpgt_ps(b,v));
    if(_mm_movemask_ps(gt)||_mm_comigt_ss(first,threshold))return true;
    // Defer exceptional inputs. COMISS in the native loop also raises
    // masked invalid for a NaN and observes denormals with the same DAZ.
    auto bad=[](__m128 x){
        auto mask=_mm_set1_epi32(0x7fffffff);
        return _mm_cmpgt_epi32(_mm_and_si128(_mm_castps_si128(x),mask),_mm_set1_epi32(0x7f7fffff));
    };
    auto h3=_mm_movelh_ps(_mm_unpacklo_ps(zero,d),first);
    if(_mm_movemask_ps(_mm_castsi128_ps(_mm_or_si128(_mm_or_si128(bad(a),bad(b)),bad(h3)))))return true;
    if constexpr(Probe){if(c){
        ++c->reject;
        auto z=_mm_shuffle_ps(zero,zero,0);
        if(!_mm_movemask_ps(_mm_or_ps(_mm_cmpgt_ps(a,z),_mm_cmpgt_ps(b,z)))&&!_mm_comigt_ss(first,zero))++c->locked;
    }}
    return false;
}
// Convert this candidate only. The matrix is the immutable local copy supplied
// by the original query. Preserve the original three multiplies and two adds,
// the fourth (padding) lane, and the native angle builder with its two atan2f
// calls and zero-vector handling. No FMA, approximations or trig caching.
using Angles=void*(*)(float*,float*);
using Remainder=float(*)(float,float);
static inline __m128 reduce(__m128 x){
    const auto pi=_mm_set_ss(get<float>(base,0x1c369c0));
    if(!_mm_comige_ss(x,_mm_set_ss(get<float>(base,0x1c369d4)))||!_mm_comige_ss(pi,x)){
        auto tau=get<float>(base,0x1c369c4);
        x=_mm_set_ss(Remainder(base+0x12da8fa)(_mm_cvtss_f32(x),tau));
        if(_mm_comigt_ss(_mm_setzero_ps(),x))x=_mm_add_ss(x,_mm_set_ss(tau));
        if(_mm_comigt_ss(x,pi))x=_mm_sub_ss(_mm_sub_ss(x,pi),pi);
    }
    return _mm_and_ps(x,_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));
}
// Read only table data produced in this same native traversal. No target,
// matrix, visibility or result survives the call. Only positive normal
// slot distances and safe projection ranges, no further FP side effects.
static __attribute__((noinline)) bool locked86(u8* h,__m128 q,__m128 d,__m128 p,__m128 limits){
    if(get<u64>(h,0x10)<10)return false;
    auto r=get<u8*>(h,8);
    if(!r)return false;
    auto v0=lane(r,0),v1=lane(r,1),a=group4(r,2),b=group4(r,6);
    auto ints=[](__m128 x){return _mm_castps_si128(x);};
    auto first=_mm_shuffle_epi32(ints(v0),0);
    auto badSlot=[&](__m128i x){
        return _mm_or_si128(_mm_cmpgt_epi32(x,first),_mm_cmpgt_epi32(_mm_set1_epi32(0x00800000),x));
    };
    auto pair=_mm_unpacklo_epi32(ints(v0),ints(v1));
    if(u32(_mm_cvtsi128_si32(first))>0x6f800000u||
       _mm_movemask_ps(_mm_castsi128_ps(_mm_or_si128(badSlot(_mm_unpacklo_epi64(pair,pair)),
            _mm_or_si128(badSlot(ints(a)),badSlot(ints(b)))))))return false;
    // q.xyz and d.xyz, padding p.w, both thresholds: normal and bounded.
    auto bad=[&](__m128 v){
        auto x=_mm_and_si128(ints(v),_mm_set1_epi32(0x7fffffff));
        return _mm_or_si128(_mm_cmpgt_epi32(_mm_set1_epi32(0x35800000),x),_mm_cmpgt_epi32(x,_mm_set1_epi32(0x49800000)));
    };
    // 0 and -0 in the padding W lane can also be safely squared.
    if((_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(
          _mm_and_si128(ints(p),_mm_set1_epi32(0x7fffffff)),_mm_setzero_si128())))&8)!=0)
        p=_mm_set1_ps(1.f);
    auto inject=[&](__m128 x){
        asm("blendps $8,%1,%0":"+x"(x):"x"(p));return x;
    };
    auto bounds=_mm_movelh_ps(limits,limits);
    return !_mm_movemask_ps(_mm_castsi128_ps(_mm_or_si128(bad(bounds),
             _mm_or_si128(bad(inject(q)),bad(inject(d))))));
}

static inline int angle(u8* obj,u8* m,float a,float b,bool can=false){
    auto r0=_mm_loadu_ps((const float*)m),r1=_mm_loadu_ps((const float*)(m+16));
    auto r2=_mm_loadu_ps((const float*)(m+32)),r3=_mm_loadu_ps((const float*)(m+48));
    auto p=_mm_loadu_ps((const float*)(obj+0x90));
    // Use integer tests before any FP operations. Reject nonfinite, huge
    // positions, unusual transforms and angle thresholds. 2^28 bounds
    // avoid overflow even in the squared projection in the angle builder.
    auto bad=[](__m128 u){
        auto bits=_mm_and_si128(_mm_castps_si128(u),_mm_set1_epi32(0x7fffffff));
        return _mm_cmpgt_epi32(bits,_mm_set1_epi32(0x4d800000));
    };
    auto suspicious=_mm_or_si128(_mm_or_si128(bad(r0),bad(r1)),_mm_or_si128(bad(r2),bad(r3)));
    auto limits=_mm_unpacklo_ps(_mm_set_ss(a),_mm_set_ss(b));
    if(_mm_movemask_ps(_mm_castsi128_ps(_mm_or_si128(suspicious,_mm_or_si128(bad(limits),bad(p))))))
        return -1;
    auto d=_mm_sub_ps(p,r3);
    _MM_TRANSPOSE4_PS(r0,r1,r2,r3);
    auto x=_mm_mul_ps(r0,_mm_shuffle_ps(d,d,0));
    auto y=_mm_mul_ps(r1,_mm_shuffle_ps(d,d,0x55));
    auto z=_mm_mul_ps(r2,_mm_shuffle_ps(d,d,0xaa));
    auto q=_mm_add_ps(_mm_add_ps(x,y),z);
    // The first strictly greatest slot wins, but slot zero cannot be
    // replaced. If it already ties or exceeds every other slot, neither
    // outcome of this angle can produce a write. No change to history.
    if(can&&get<u64>(m,0x48)==10){
        auto h=get<u8*>(m,0x50);
        if(h&&get<u64>(h,0x18)==10&&locked86(h,q,d,p,limits)&&plainMath())return 2;
    }
    alignas(16) float pos[4],angles[4];
    _mm_store_ps(pos,q);
    _mm_store_ss(pos+3,_mm_shuffle_ps(p,p,0xff));
    Angles(base+0x4e100)(angles,pos);
    auto pitch=reduce(_mm_load_ss(angles));
    auto yaw=reduce(_mm_load_ss(angles+1));
    return !_mm_comigt_ss(pitch,_mm_set_ss(b))&&!_mm_comigt_ss(yaw,_mm_set_ss(a));
}
template<bool Probe>
static u8 check(u8* obj,u8* m,float a,float b){
    Counts* c=nullptr;
    auto stock=[&](){
        auto pass=CheckAngle(base+0x481860)(obj,m,a,b);
        if constexpr(Probe){if(c)c->passed+=pass!=0;}
        return pass;
    };
    if constexpr(Probe){
        c=local.current;
        if(c)++c->calls;
        if(!c||(local.control&&!lockEnabled))return stock();
    }
    // m is task+0x10 at the pinned call site (lea rdx,[rcx+0x10]).
    // Respect replacement entry points loaded after initial verification.
    auto mode=_mm_getcsr();
    if((mode&0x1f80)!=0x1f80||get<ptr>(m-16,0)!=base+table||
       get<u64>(base,0x481860)!=0x00e8ec8148c48b48ULL||
       get<u64>(base,0x4e100)!=0x83485708245c8948ULL||
       get<ptr>(base,table+8)!=base+visitor)
        return stock();
    // Only nearest rounding and an already set precision flag. The
    // projection still runs, preserving all effects of its own arithmetic.
    const bool can=lockEnabled&&(!Probe||!local.control)&&(mode&0x6020)==0x20;
    auto pass=angle(obj,m,a,b,can);
    if(pass==2){
        if constexpr(Probe)++c->early;
        return 0;
    }
    if(pass<0)return stock();
    if(!pass)return 0;
    if constexpr(Probe)++c->passed;
    return keep<Probe>(obj,m,c)?1:0;
}
static void flush(Window& w,u64 now){
    auto saved=_mm_getcsr();auto error=GetLastError();
    {
        LARGE_INTEGER hz{};
        if(QueryPerformanceFrequency(&hz)&&hz.QuadPart>0){
            ProbeLog log;char line[420];
            for(int i=0;i<2;++i){
                auto& v=w.arm[i];auto& c=v.c;
                if(v.walks)snprintf(line,sizeof line,"HUMAN_TARGET tid=%lu up=%llu span=%llu hz=%llu arm=%d walks=%llu ticks=%llu calls=%llu passed=%llu full=%llu reject=%llu locked=%llu early=%llu",
                    GetCurrentThreadId(),now,now-w.start,u64(hz.QuadPart),i,v.walks,v.ticks,c.calls,c.passed,c.full,c.reject,c.locked,c.early);
                if(v.walks)log.line(line);
                v={};
            }
            w.start=now;
        }
    }
    _mm_setcsr(saved);SetLastError(error);
}
// Only the Test profile counts complete traversals. Logging is outside
// the registry walk, after the native lock has been released.
static void scan(u8* registry,int team,u8* task){
    auto native=Search(base+0x5e0f20);
    auto& w=local;
    if(w.current){
        auto* saved=w.current;w.current=nullptr;
        native(registry,team,task);w.current=saved;return;
    }
    if(!w.seed){w.seed=GetCurrentThreadId()^0xa23b0921u;w.start=GetTickCount64();}
    auto& x=w.seed;x^=x<<13;x^=x>>17;x^=x<<5;
    w.control=!optimize||!(x&7u);
    auto& t=w.arm[w.control?0:1];w.current=&t.c;
    auto begin=ant::clockTicks();native(registry,team,task);
    t.ticks+=ant::clockTicks()-begin;++t.walks;
    w.current=nullptr;auto now=GetTickCount64();
    if(now-w.start>=5000)flush(w,now);
}
static bool install(bool on,bool probe){
    if(!on&&!probe)return true;
    if(!valid())return false;
    optimize=on;
    if(lockEnabled){
        const auto runtime=GetModuleHandleW(L"ucrtbase.dll");
        mathEntry=runtime?(ptr)GetProcAddress(runtime,"atan2f"):nullptr;
        if(!on||!mathEntry)lockEnabled=false;
    }
    Edit edits[]={{gate,5,probe?(ptr)check<true>:(ptr)check<false>},{walk,5,(ptr)scan}};
    return commitEdits(edits,probe?2:1,valid);
}
}
