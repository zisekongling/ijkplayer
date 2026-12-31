/* Host-controlled source queue; calls the player's actual Android audio consumer.
 * No Android audio output device, media transport, or real-time clock. */
#if !defined(SOURCE_FILE)
#define SOURCE_FILE "ff_ffplay.c"
#endif
#include SOURCE_FILE
#undef printf
static FFPlayer player; static VideoState state;
static int left, produced, val, fmt;
int SDL_LockMutex(SDL_mutex*m){return 0;}
int SDL_UnlockMutex(SDL_mutex*m){return 0;}
int SDL_CondSignal(SDL_cond*c){return 0;}
void SDL_VoutUnrefYUVOverlay(SDL_VoutOverlay*a){(void)a;}
Uint64 SDL_GetTickHR(void){return 0;}
int __android_log_print(int p,const char *tag,const char *f,...){return 0;}
int SDL_CondWait(SDL_cond*c,SDL_mutex*m){
 FrameQueue *q=&state.sampq;
 if(!left){state.audioq.abort_request=1;return 0;}
 --left;Frame *x=&q->queue[q->windex];AVFrame*a=x->frame;av_frame_unref(a);a->channels=2;a->channel_layout=AV_CH_LAYOUT_STEREO;a->sample_rate=48000;a->nb_samples=1024;a->format=fmt;
 if(av_frame_get_buffer(a,0)<0) abort();
 if(fmt==AV_SAMPLE_FMT_S16){for(int i=0;i<2048;++i)((int16_t*)a->data[0])[i]=val;}
 else for(int ch=0;ch<2;ch++)for(int i=0;i<1024;++i)((float*)a->data[ch])[i]=val/32768.0f;
 x->pts=produced++*1024./48000.;x->serial=state.audioq.serial;
 frame_queue_push(q);return 0;
}
static void setup(void){
 memset(&player,0,sizeof(player));memset(&state,0,sizeof(state));player.is=&state;player.soundtouch_enable=1;
 state.auddec.first_frame_decoded=1;state.audio_st=(AVStream*)1;state.av_sync_type=AV_SYNC_AUDIO_MASTER;
 state.audioq.serial=1;state.audio_src.channels=2;state.audio_src.channel_layout=AV_CH_LAYOUT_STEREO;state.audio_src.freq=48000;state.audio_src.fmt=AV_SAMPLE_FMT_S16;state.audio_tgt=state.audio_src;
 state.sampq.max_size=4;state.sampq.pktq=&state.audioq;state.sampq.keep_last=1;for(int i=0;i<4;++i)state.sampq.queue[i].frame=av_frame_alloc();
 state.handle=ijk_soundtouch_create();produced=0;
}
static void finish(void){for(int i=0;i<4;++i)av_frame_free(&state.sampq.queue[i].frame);swr_free(&state.swr_ctx);ijk_soundtouch_destroy(state.handle);av_freep(&state.audio_buf1);av_freep(&state.audio_new_buf);}
static int run(int blocks,int level,float rate,int *frames){
 left=blocks;val=level;player.pf_playback_rate=rate;state.audioq.abort_request=0;*frames=0;int maxamp=0;
 for(int bytes;(bytes=audio_decode_frame(&player))>=0;){if(bytes%4)abort();*frames+=bytes/4;for(int i=0;i<bytes/2;i++){int v=((int16_t*)state.audio_buf)[i];if(abs(v)>maxamp)maxamp=abs(v);}}
 return maxamp;
}
int main(void){
 for(int m=0;m<3;++m){fmt=AV_SAMPLE_FMT_FLTP;setup();int f,after;
  run(40,12000,.9f,&f);if(m==1)state.audioq.serial++;if(m==2)run(4,0,1.f,&f);
  int peak=run(40,0,.94f,&after);printf("boundary=%d new_frames=%d old_peak=%d\n",m,after,peak);finish();}
 for(int k=0;k<2;k++){fmt=k?AV_SAMPLE_FMT_FLTP:AV_SAMPLE_FMT_S16;
  for(int r=1;r<=2;r++){setup();int f;int amp=run(150,12000,r,&f);
  printf("fmt=%s requested=%dx in_frames=153600 out_frames=%d peak=%d\n",k?"fltp":"s16",r,f,amp);finish();}}
 return 0;
}
