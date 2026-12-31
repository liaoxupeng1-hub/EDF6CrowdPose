#pragma once
// Included inside rows98. Admission and every game write are owned by the
// caller. A hint contains only addresses from this group. It does not load
// node links or touch the physics world before the original write barrier.
static bool ahead=false,details=false;
static inline Result collect45(u8* part,unsigned n,Batch& work,Audit& a,uintptr_t& lo,uintptr_t& hi){
    int active=0;
    for(unsigned i=0;i<n;i++,part+=192){
        if(!part[0xa4])continue;
        const int mode=get<int>(part,0x9c);
        if(mode!=1){
            a.active=active;a.mode=mode;a.first=int(i)+1;
            return Result::mixed;
        }
        const auto dest=get<uintptr_t>(part,0xb0);
        if(!foot86::range(dest,160)||(dest&15)){a.active=active;return Result::layout;}
        // Only the lines intersecting the current validated output range.
        // PREFETCHT0 does not claim exclusive ownership, nor publish a result.
        _mm_prefetch(reinterpret_cast<const char*>(dest+96),_MM_HINT_T0);
        _mm_prefetch(reinterpret_cast<const char*>(dest+159),_MM_HINT_T0);
        lo=std::min(lo,dest+96);hi=std::max(hi,dest+160);
        work.nodes[active]=(u8*)dest;
        // readAndCompute supplies world before first use. A rejected batch
        // is discarded. No initialization of the unused pointer is needed.
        work.inputs[active].local=get<const float*>(part,8);
        ++active;
    }
    a.active=active;
    return active>=4?Result::ok:Result::shape;
}

// QPC stamps at the existing disjoint sample rate only. No per-part timing.
// Times cover the same interval as BERSERK_ROWS. On rejection the first
// segment ends immediately before the native fallback. No second traversal.
struct Stamp { u64 prepared,submitted,finished,rejected; };
struct Timings {
    u64 valid,invalid,prepare,put,finish,leave,failPrepare,fallback;
    u64 accepted,parts,mixed,shape,other,mode2,mode4,mixedTicks;
    u64 maxOk,maxFail;
    inline void add(const Stamp& s,const Audit& a,Result result,u64 start,u64 end){
        if(result==Result::ok){
            if(start>s.prepared||s.prepared>s.submitted||s.submitted>s.finished||s.finished>end){++invalid;return;}
            ++accepted;parts+=a.active;
            prepare+=s.prepared-start;put+=s.submitted-s.prepared;
            finish+=s.finished-s.submitted;leave+=end-s.finished;
            maxOk=std::max(maxOk,end-start);
        }else{
            if(start>s.rejected||s.rejected>end){++invalid;return;}
            failPrepare+=s.rejected-start;fallback+=end-s.rejected;
            maxFail=std::max(maxFail,end-start);
            if(result==Result::mixed){
                ++mixed;mode2+=a.mode==2;mode4+=a.mode==4;mixedTicks+=end-s.rejected;
            }else if(result==Result::shape)++shape;
            else ++other;
        }
        ++valid;
    }
};
struct Breakdown {
    Timings arm[2];
    u64 mode2,mode4,layout,numeric,foreign;
    inline void count(const Audit& a,Result result){
        switch(result){
            case Result::ok:case Result::shape:break;
            case Result::mixed:mode2+=a.mode==2;mode4+=a.mode==4;break;
            case Result::layout:++layout;break;
            case Result::numeric:++numeric;break;
            case Result::foreign:++foreign;break;
        }
    }
    void emit(ProbeLog& log,u64 up,u32 table,unsigned n)const{
        for(unsigned i=0;i<2;++i){
            const auto& x=arm[i];
            // Whole-window first-rejection totals only on arm zero.
            if(i&&!(x.valid||x.invalid))continue;
            char line[1152];
            const int len=snprintf(line,sizeof line,
                "BERSERK_COST tid=%lu up=%llu table=%lu slots=%u arm=%u n=%llu invalid=%llu ok=%llu parts=%llu mixed=%llu shape=%llu other=%llu mode2=%llu mode4=%llu"
                " prep=%llu put=%llu finish=%llu leave=%llu reject=%llu fallback=%llu mixed_fallback=%llu max_ok=%llu max_fail=%llu"
                " all_mode2=%llu all_mode4=%llu all_layout=%llu all_numeric=%llu all_foreign=%llu",
                GetCurrentThreadId(),up,table,n,i,x.valid,x.invalid,x.accepted,x.parts,x.mixed,x.shape,x.other,x.mode2,x.mode4,
                x.prepare,x.put,x.finish,x.leave,x.failPrepare,x.fallback,x.mixedTicks,x.maxOk,x.maxFail,
                i?0ULL:mode2,i?0ULL:mode4,i?0ULL:layout,i?0ULL:numeric,i?0ULL:foreign);
            if(len>0&&size_t(len)<sizeof line)log.line(line);
        }
    }
};
