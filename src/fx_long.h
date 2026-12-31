#pragma once
// Included inside fx, only used by the 32-byte compute-input row.
// Its original four entries always hold the four most recent lengths.
// The extra entries are searched only when all four missed. Keep the
// original use stamps: a promotion or demotion transfers a single owner
// without taking another reference or changing any native handle.
// 32 is opt-in. The 16-slot default retains its small linear tail.
static unsigned longSlots=4;
struct LongTail {
    static constexpr unsigned budget=4*maximum;
    Slot extra[28];
    // Only used in the experimental tier. 0 means absent, 1..28 index
    // the dense tail. No address is stored in this table.
    u8 position[maximum+1];
    unsigned count, elements; // live extra count, elements across BOTH tiers

    void clear(){
        while(count){
            Slot& item=extra[--count];
            if(longSlots==32)position[item.length]=0;
            item.drop();
        }
        elements=0;
    }
    __attribute__((noinline)) bool promote(Slot& oldest,unsigned n){
        if(longSlots==32){
            const u8 pos=position[n];
            if(!pos)return false;
            Slot& item=extra[pos-1];
            position[n]=0;
            position[oldest.length]=pos;
            Slot tmp=item;item=oldest;oldest=tmp;
            return true;
        }
        for(unsigned i=0;i<count;++i){
            if(extra[i].length!=n)continue;
            Slot tmp=extra[i];
            extra[i]=oldest;
            oldest=tmp;
            return true;
        }
        return false;
    }
    // Only after the original factory and descriptor checks succeeded.
    // A failed creation therefore cannot displace a working resource.
    __attribute__((noinline)) void replace(Slot& oldest,unsigned n){
        const unsigned limit=longSlots-4;
        elements+=n;
        while(count && (count==limit || elements>budget)){
            unsigned k=0;
            for(unsigned i=1;i<count;++i)
                if(extra[i].used<extra[k].used)k=i;
            elements-=extra[k].length;
            if(longSlots==32)position[extra[k].length]=0;
            extra[k].drop();
            --count;
            if(k!=count){
                extra[k]=extra[count];
                if(longSlots==32)position[extra[k].length]=u8(k+1);
                extra[count]={};
            }
        }
        if(!oldest.length)return;
        // Even after all older resources have left, the fifth length may
        // not fit. Four valid lengths always fit within the byte budget.
        if(elements>budget){
            elements-=oldest.length;
            oldest.drop();
        }else{
            if(longSlots==32)position[oldest.length]=u8(count+1);
            extra[count++]=oldest;
            oldest={};
        }
    }
};
static_assert(LongTail::budget*bytesPerItem[3]==2*1024*1024);

