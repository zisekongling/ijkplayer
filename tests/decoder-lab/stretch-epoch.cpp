#include "ijksoundtouch_wrap.h"
#include "SoundTouch.h"
#include <cstdint>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <string>
#include <cassert>
using namespace soundtouch;
struct Stats {
  long long samples=0, stale=0, wrongsign=0;
  int maxabs=0;
};
static void feed(void *h,int val,float speed,int channels,int frames,Stats &s) {
    std::vector<int16_t> buf(32768/sizeof(int16_t),0);
    std::fill_n(buf.data(),frames*channels,static_cast<int16_t>(val));
    int bytes=ijk_soundtouch_translate(h,buf.data(),speed,1.0f/speed,frames,32768,channels,48000);
    assert(bytes>=0 && bytes<=32768 && bytes %(2*channels)==0);
    for (int i=0;i<bytes/2;i++) {
        s.stale += (buf[i]>5000);
        s.wrongsign += (val<0 && buf[i]>5000);
        s.maxabs=std::max(s.maxabs,std::abs((int)buf[i]));
        s.samples++;
    }
}
int main() {
    int failed=0, cases=0;
    for (int channels : {1,2}) for(float oldRate : {.90f,1.5f}) for(int oldBlocks: {1,5,10,40}) {
      for (int boundaryMode: {0,1,2,3,4}) {
        void *handle=ijk_soundtouch_create();
        SoundTouch *st=static_cast<SoundTouch *>(handle);
        Stats old, newEpoch;
        for (int i=0;i<oldBlocks;i++) feed(handle,12000,oldRate,channels,1024,old);
        int pending=st->numUnprocessedSamples(), ready=st->numSamples();
        // Serial seek or passing through 1x (native code bypasses library at 1x).
        if (boundaryMode==1) st->flush();
        IJKSoundTouchEpoch epoch={7,1};
        if (boundaryMode==2) ijk_soundtouch_begin_block(handle,&epoch,8,1); // seek
        if (boundaryMode==3) {ijk_soundtouch_begin_block(handle,&epoch,7,0);ijk_soundtouch_begin_block(handle,&epoch,7,1);} // 1x interval
        if (boundaryMode==4) ijk_soundtouch_begin_block(handle,&epoch,7,1); // same timeline (rate changes)
        int postPending=st->numUnprocessedSamples(), postReady=st->numSamples();
        // New epoch PCM is silence: any large amplitude is historical.
        for (int i=0;i<35;i++) feed(handle,0,.94f,channels,1024,newEpoch);
        std::printf("ch=%d oldrate=%.2f oldblocks=%d mode=%s oldout=%lld pending=%d ready=%d postpending=%d postready=%d newout=%lld stale=%lld peak=%d\n", channels,oldRate,oldBlocks,boundaryMode==0?"none":boundaryMode==1?"flush":boundaryMode==2?"serial":boundaryMode==3?"unity":"continuous",old.samples/channels,pending,ready,postPending,postReady,newEpoch.samples/channels,newEpoch.stale/channels,newEpoch.maxabs);
        if(boundaryMode==2 || boundaryMode==3) {if(newEpoch.maxabs!=0 || newEpoch.samples==0) failed++;}
        else if(newEpoch.stale==0) failed++;
        ++cases; ijk_soundtouch_destroy(handle);
      }
    }
    std::printf("cases=%d clear_fail=%d\n",cases,failed);
    return failed?1:0;
}
