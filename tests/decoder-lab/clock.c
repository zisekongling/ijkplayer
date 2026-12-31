/* Include production functions verbatim. Fake only the monotonic clock and device audio control. */
#define av_gettime_relative probe_now_us
#define SDL_AoutPauseAudio probe_set_audio_pause
#include "ff_ffplay.c"
#undef printf
#include <time.h>
static volatile unsigned ticks; static int64_t us; static int last_pause;
int64_t probe_now_us(void){++ticks;return us;}
void probe_set_audio_pause(SDL_Aout *out,int state){(void)out;last_pause=state;}
static void setup(FFPlayer *f,VideoState *s) {
   memset(f,0,sizeof(*f));memset(s,0,sizeof(*s));f->is=s;
   s->audioq.serial=1;s->videoq.serial=1;s->audio_st=(AVStream*)1; s->video_st=(AVStream*)1;
   s->av_sync_type=AV_SYNC_AUDIO_MASTER; us=10000000;
   init_clock(&s->vidclk,&s->videoq.serial);init_clock(&s->audclk,&s->audioq.serial);init_clock(&s->extclk,&s->extclk.serial);
   set_clock(&s->audclk,2.,1);set_clock(&s->vidclk,2.,1);set_clock(&s->extclk,2.,1);
   s->frame_timer=10.;
}
static int stats_cmp(const void *a,const void*b){double x=*(double*)a,y=*(double*)b;return (x>y)-(x<y);}
static double thread_ns(void){struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e9+t.tv_nsec;}
static volatile long observed;
#define TEST(c) do {total++; ok+=!!(c);} while (0)
int main(void) {
   FFPlayer f;VideoState s; int total=0,ok=0;
   for(int rate=1;rate<=3;rate++){
     setup(&f,&s);s.audclk.speed=s.vidclk.speed=rate;
     us+=30000;double a=get_master_clock(&s),v=get_clock(&s.vidclk);
     toggle_pause_l(&f,1);double pa=get_master_clock(&s),pv=get_clock(&s.vidclk);
     TEST(fabs(a-pa)<.00001 && fabs(v-pv)<.00001 && last_pause==1);
     us+=2000000;toggle_pause_l(&f,1);TEST(fabs(get_master_clock(&s)-pa)<.00001);
     us+=3000000;toggle_pause_l(&f,0);TEST(fabs(get_master_clock(&s)-pa)<.00001 && fabs(s.frame_timer-15.)<.00001 && last_pause==0);
     us+=20000;TEST(fabs(get_master_clock(&s)-(pa+.02*rate))<.00001);
   }
   setup(&f,&s);us+=10000;s.buffering_on=1;stream_update_pause_l(&f);
   us+=10000;toggle_pause_l(&f,1); us+=10000;s.buffering_on=0;stream_update_pause_l(&f);
   TEST(s.paused==1 && last_pause==1);us+=1980000;toggle_pause_l(&f,0);
   TEST(fabs(s.frame_timer-12.)<.00001 && fabs(get_master_clock(&s)-2.01)<.00001);
   setup(&f,&s);AVFormatContext ic={0};s.ic=&ic;s.seek_pos=15000000;s.audioq.serial++;
   TEST(ffp_get_current_position_l(&f)==15000);
   set_clock(&s.audclk,15.25,s.audioq.serial);TEST(ffp_get_current_position_l(&f)==15250);
   setup(&f,&s);toggle_pause_l(&f,1);s.audioq.serial++;s.videoq.serial++;
   us+=5000000; set_clock(&s.vidclk,90.0,s.videoq.serial);toggle_pause_l(&f,0);
   TEST(fabs(s.frame_timer-15.)<.00001 && fabs(get_clock(&s.vidclk)-90.0)<.00001);
   setup(&f,&s);s.audio_st=NULL;us+=20000;toggle_pause_l(&f,1);double ext=get_master_clock(&s);us+=3000000;toggle_pause_l(&f,0);
   TEST(fabs(ext-2.02)<.00001 && fabs(get_master_clock(&s)-ext)<.00001);
   setup(&f,&s);s.audio_video_stall=1;s.audclk.paused=1;
   us+=100000;toggle_pause_l(&f,1);us+=100000;toggle_pause_l(&f,0);TEST(last_pause==1 && s.audclk.paused && fabs(get_master_clock(&s)-2.)<.00001);
   setup(&f,&s);s.audio_preroll_pending=1;toggle_pause_l(&f,1);toggle_pause_l(&f,0);TEST(last_pause==1);
   /* 64 x 1024 control cycles. Does not represent whole-player CPU. */
   setup(&f,&s);s.ic=&ic;ticks=0;double ts[64];for(int j=0;j<64;++j){double a=thread_ns();for(int i=0;i<1024;++i){us+=13;toggle_pause_l(&f,1);us+=37;toggle_pause_l(&f,0);observed+=ffp_get_current_position_l(&f);}ts[j]=(thread_ns()-a)/1024.;}
   qsort(ts,64,sizeof(ts[0]),stats_cmp);printf("checks=%d/%d monotonic_calls=%u cycles=65536 ns_per_control_cycle_p50=%.1f p95=%.1f peak=%.1f\n",ok,total,ticks,ts[31],ts[60],ts[63]);
   return ok==total?0:1;
}
