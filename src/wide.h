#pragma once
// Included inside namespace proxy. Process eight independent live node
// matrices on AVX. Optionally pack a final group of 5..7 lanes. No heap or
// worker pointers. Preserve all W lanes and the original operation order.
static bool wideEnabled=false,wideTail=false;
#ifdef FIXTURE
static thread_local u64 octets=0;
#endif
#pragma GCC push_options
#pragma GCC target("avx,no-fma")
namespace eight {
struct Axes {__m256 x,y,z;};
static inline Axes cross8(Axes a,Axes b){
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static inline bool normalize(Axes& v){
    auto d=plusV(plusV(v.y*v.y,v.x*v.x),v.z*v.z);
    auto good=_mm256_and_ps(_mm256_cmp_ps(d,_mm256_setzero_ps(),_CMP_GT_OQ),
                            _mm256_cmp_ps(d,_mm256_set1_ps(FLT_MAX),_CMP_LE_OQ));
    if(_mm256_movemask_ps(good)!=255)return false;
    auto len=_mm256_sqrt_ps(d);
    v={v.x/len,v.y/len,v.z/len};
    return true;
}
static inline void transpose(__m256& a,__m256& b,__m256& c,__m256& d){
    auto l=_mm256_unpacklo_ps(a,b),r=_mm256_unpackhi_ps(a,b);
    auto u=_mm256_unpacklo_ps(c,d),v=_mm256_unpackhi_ps(c,d);
    a=_mm256_shuffle_ps(l,u,0x44);b=_mm256_shuffle_ps(l,u,0xee);
    c=_mm256_shuffle_ps(r,v,0x44);d=_mm256_shuffle_ps(r,v,0xee);
}
static inline __m256 read2(const Matrix* m,int off){
    return _mm256_set_m128(_mm_load_ps(m[4].v+off),_mm_load_ps(m[0].v+off));
}
static inline Axes getAxes(const Matrix* m,int off,__m256& w){
    Axes r{read2(m,off),read2(m+1,off),read2(m+2,off)};
    w=read2(m+3,off);
    transpose(r.x,r.y,r.z,w);return r;
}
static inline void write2(Matrix* m,int off,__m256 v){
    _mm_store_ps(m->v+off,_mm256_castps256_ps128(v));
    _mm_store_ps(m[4].v+off,_mm256_extractf128_ps(v,1));
}
static inline void putAxes(Matrix* m,int off,Axes r,__m256 w){
    transpose(r.x,r.y,r.z,w);
    write2(m,off,r.x);write2(m+1,off,r.y);write2(m+2,off,r.z);write2(m+3,off,w);
}
static inline __attribute__((always_inline)) bool normalize8(Matrix* out){
    __m256 wx,wy,wz;
    Axes x=getAxes(out,0,wx),z=getAxes(out,8,wz);
    getAxes(out,4,wy);
    if(!normalize(x))return false;
    Axes y=cross8(z,x);
    if(!normalize(y))return false;
    z=cross8(x,y);
    if(!normalize(z))return false;
    putAxes(out,0,x,wx);putAxes(out,4,y,wy);putAxes(out,8,z,wz);
    return true;
}
static bool run(const Input* in,Matrix* out,int n){
    while(n>=8){
#ifdef FIXTURE
        ++octets;
#endif
        for(int j=0;j<8;j++)compose(in[j],out[j]);
        if(!normalize8(out))return false;
        in+=8;out+=8;n-=8;
    }
    // A 5..7 tail already reserves 8 matrices (the last group rounds to 4).
    // Use the same padding as compute(), repeating the fifth valid input.
    if(n>=5&&wideTail){
        const auto csr=_mm_getcsr();
        if((csr&0x1f80)!=0x1f80)return compute(in,out,n);
        Matrix tail[8];
        for(int j=0;j<n;++j)compose(in[j],tail[j]);
        for(int j=n;j<8;++j)tail[j]=tail[4];
        if(normalize8(tail)){
            memcpy(out,tail,sizeof tail);
            if(logging&&!usage::seen[usage::tail].load(std::memory_order_relaxed)){
                const auto after=_mm_getcsr();
                usage::once(usage::tail,u32(n));
                _mm_setcsr(after);
            }
            return true;
        }
        // Recreate exact partial scratch output and sticky flags on failure.
        _mm_setcsr(csr);
    }
    return !n || compute(in,out,n);
}
}
#pragma GCC pop_options
