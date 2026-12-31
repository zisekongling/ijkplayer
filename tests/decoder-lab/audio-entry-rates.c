/* Host-controlled source queue; calls the player's actual Android audio consumer.
 * No Android audio output device, media transport, or real-time clock. */
#if !defined(SOURCE_FILE)
#define SOURCE_FILE "ff_ffplay.c"
#endif
#include SOURCE_FILE
#undef printf
static FFPlayer player; static VideoState state;
static int left, produced, val, fmt, channels, hz;
static uint64_t fingerprint;static int timings;static double work[200];
static double ms(void){struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1000.+t.tv_nsec/1.e6;}
static int cmp(const void*a,const void*b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
int SDL_LockMutex(SDL_mutex*m){return 0;}
int SDL_UnlockMutex(SDL_mutex*m){return 0;}
int SDL_CondSignal(SDL_cond*c){return 0;}
void SDL_VoutUnrefYUVOverlay(SDL_VoutOverlay*a){(void)a;}
Uint64 SDL_GetTickHR(void){return 0;}
int __android_log_print(int p,const char *tag,const char *f,...){return 0;}
int SDL_CondWait(SDL_cond*c,SDL_mutex*m){
 FrameQueue *q=&state.sampq;
 if(!left){state.audioq.abort_request=1;return 0;}
 --left;Frame *x=&q->queue[q->windex];AVFrame*a=x->frame;av_frame_unref(a);a->channels=channels;a->channel_layout=channels==2?AV_CH_LAYOUT_STEREO:AV_CH_LAYOUT_MONO;a->sample_rate=hz;a->nb_samples=1024;a->format=fmt;
 if(av_frame_get_buffer(a,0)<0) abort();
 if(fmt==AV_SAMPLE_FMT_S16){for(int i=0;i<1024*channels;++i)((int16_t*)a->data[0])[i]=val;}
 else for(int ch=0;ch<channels;ch++)for(int i=0;i<1024;++i)((float*)a->data[ch])[i]=val/32768.0f;
 x->pts=produced++*1024./hz;x->serial=state.audioq.serial;
 frame_queue_push(q);return 0;
}
static void setup(void){
 memset(&player,0,sizeof(player));memset(&state,0,sizeof(state));player.is=&state;player.soundtouch_enable=1;
 state.auddec.first_frame_decoded=1;state.audio_st=(AVStream*)1;state.av_sync_type=AV_SYNC_AUDIO_MASTER;
 state.audioq.serial=1;state.audio_src.channels=channels;state.audio_src.channel_layout=channels==2?AV_CH_LAYOUT_STEREO:AV_CH_LAYOUT_MONO;state.audio_src.freq=hz;state.audio_src.fmt=AV_SAMPLE_FMT_S16;state.audio_tgt=state.audio_src;
 state.sampq.max_size=4;state.sampq.pktq=&state.audioq;state.sampq.keep_last=1;for(int i=0;i<4;++i)state.sampq.queue[i].frame=av_frame_alloc();
 state.handle=ijk_soundtouch_create();produced=0;
}
static void finish(void){for(int i=0;i<4;++i)av_frame_free(&state.sampq.queue[i].frame);swr_free(&state.swr_ctx);ijk_soundtouch_destroy(state.handle);av_freep(&state.audio_buf1);av_freep(&state.audio_new_buf);}
static int run(int blocks,int level,float rate,int *frames){
 left=blocks;val=level;player.pf_playback_rate=rate;state.audioq.abort_request=0;*frames=0;int maxamp=0;timings=0;fingerprint=1469598103934665603ULL;
 for(;;){double t=ms();int bytes=audio_decode_frame(&player);double elapsed=ms()-t;if(bytes<0)break;if(timings>=200||bytes%(2*channels))abort();work[timings++]=elapsed;*frames+=bytes/(2*channels);for(int i=0;i<bytes/2;i++){int v=((int16_t*)state.audio_buf)[i];if(abs(v)>maxamp)maxamp=abs(v);fingerprint^=(uint16_t)v;fingerprint*=1099511628211ULL;}}
 return maxamp;
}
int main(void){
 float rates[]={.5f,.9f,1.f,1.25f,2.f,3.f};
 for(int format=0;format<2;format++)for(channels=1;channels<=2;channels++)for(hz=44100;hz<=48000;hz+=3900)for(int r=0;r<6;r++){
  fmt=format?AV_SAMPLE_FMT_FLTP:AV_SAMPLE_FMT_S16;setup();int f;int amp=run(80,12000,rates[r],&f);
  if(!timings||!f||amp!=12000)abort();qsort(work,timings,sizeof(work[0]),cmp);
  printf("fmt=%s ch=%d hz=%d rate=%.2f frames=%d hash=%016llx p95_ms=%.3f max_ms=%.3f allocated=%d resampler=%d\n",format?"fltp":"s16",channels,hz,rates[r],f,(unsigned long long)fingerprint,work[(95*timings+99)/100-1],work[timings-1],!!state.audio_new_buf,!!state.swr_ctx);finish();}
 return 0;
}
