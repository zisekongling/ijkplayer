/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Normal producer & consumer: only the published by-value geometry crosses
 * the codec mutex. Never let the consumer touch codecpar/its extradata. */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
#include "libavformat/avformat.h"
#include "ijkmedia/ijkplayer/android/pipeline/avc_resolution_probe.h"

typedef struct { pthread_mutex_t m; IJKFrameGeometry g; unsigned stop,reads,errors; } Shared;
typedef struct { AVFormatContext *ctx; AVPacket p; AVCodecParameters *par; } Input;
static void *reader(void *param) {
  Shared *s=param;
  while(!__atomic_load_n(&s->stop,__ATOMIC_ACQUIRE)) {
    pthread_mutex_lock(&s->m); IJKFrameGeometry g=s->g; pthread_mutex_unlock(&s->m);
    if(!((g.width==320 && g.height==180 && g.sar.num==1 && g.sar.den==1) ||
         (g.width==180 && g.height==480 && g.sar.num==4 && g.sar.den==3)))s->errors++;
    s->reads++; if(!(s->reads%128))sched_yield();
  }return NULL;
}
static double cpu_us(void) {struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1e6+t.tv_nsec/1e3;}
static int cmp(const void *aa,const void *bb){double a=*(double*)aa,b=*(double*)bb;return (a>b)-(a<b);}
int main(int n,char **argv) {
  if(n!=3)return 1;
  Input input[2]={0};Shared sh={.m=PTHREAD_MUTEX_INITIALIZER};pthread_t t;
  for(int i=0;i<2;i++){Input *f=&input[i];if(avformat_open_input(&f->ctx,argv[i+1],NULL,NULL)<0 || avformat_find_stream_info(f->ctx,NULL)<0 || av_read_frame(f->ctx,&f->p)<0)return 2;f->par=f->ctx->streams[0]->codecpar;}
  AVCodecParameters *cur=avcodec_parameters_alloc(); if(!cur || avcodec_parameters_copy(cur,input[0].par)<0) return 3;
  cur->sample_aspect_ratio=(AVRational){1,1};sh.g=ijk_frame_geometry(cur,0);pthread_create(&t,NULL,reader,&sh);
  double times[120];int correct=0;
  for(int i=0;i<120;i++){
    int kind=(i+1)%2;Input *f=&input[kind];double st=cpu_us();
    int got=ijk_probe_avc_resolution(cur,avcodec_find_decoder(AV_CODEC_ID_H264),&f->p,f->par->extradata,f->par->extradata_size);
    times[i]=cpu_us()-st;
    cur->sample_aspect_ratio=kind?(AVRational){4,3}:(AVRational){1,1};
    if(got==1 && cur->width==f->par->width && cur->height==f->par->height)correct++;
    pthread_mutex_lock(&sh.m);sh.g=ijk_frame_geometry(cur,kind?90:0);pthread_mutex_unlock(&sh.m);
  }
  __atomic_store_n(&sh.stop,1,__ATOMIC_RELEASE);pthread_join(t,NULL);pthread_mutex_destroy(&sh.m);qsort(times,120,sizeof(times[0]),cmp);
  printf("switches=%d reads=%u mixed=%u p50_cpu_us=%.1f p95_cpu_us=%.1f peak_cpu_us=%.1f\n",correct,sh.reads,sh.errors,times[59],times[113],times[119]);
  avcodec_parameters_free(&cur);for(int i=0;i<2;i++){av_packet_unref(&input[i].p);avformat_close_input(&input[i].ctx);}
  return correct==120 && sh.reads && !sh.errors?0:1;
}
