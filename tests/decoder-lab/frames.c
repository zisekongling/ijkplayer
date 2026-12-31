/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Measure local decode only. One POSIX thread, one file, no rendering/audio or
 * network. Attribute send_packet work to the packet that yields the next frame. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <inttypes.h>
#include "libavformat/avformat.h"
static double cpu_ms(void){struct timespec t;clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static int cmp(const void *aa,const void *bb){double a=*(double*)aa,b=*(double*)bb;return (a>b)-(a<b);}
int main(int argc,char**argv){
 if(argc!=2)return 2;
 AVFormatContext *f=NULL;AVCodecContext*c=NULL;AVPacket *p=av_packet_alloc();AVFrame*a=av_frame_alloc();if(!a||!p)return 2;
 if(avformat_open_input(&f,argv[1],NULL,NULL)<0||avformat_find_stream_info(f,NULL)<0)return 2;
 AVStream *s=f->streams[0];const AVCodec*dec=avcodec_find_decoder(s->codecpar->codec_id);if(!dec)return 3;
 c=avcodec_alloc_context3(dec);if(!c||avcodec_parameters_to_context(c,s->codecpar)<0)return 2;c->thread_count=1;if(avcodec_open2(c,dec,NULL)<0)return 3;
 int n=0,monotone=1,drain=0;int64_t prev=AV_NOPTS_VALUE;double work[64],sum=0,pending=0;
 uint64_t fingerprint=1469598103934665603ULL;
 do{int e=av_read_frame(f,p);if(e<0)drain=1;else if(p->stream_index!=0){av_packet_unref(p);continue;}
  double st=cpu_ms();e=avcodec_send_packet(c,drain?NULL:p);pending+=cpu_ms()-st;av_packet_unref(p);if(e<0 && e!=AVERROR_EOF)return 4;
  while(1){st=cpu_ms();e=avcodec_receive_frame(c,a);pending+=cpu_ms()-st;if(e==AVERROR_EOF||e==AVERROR(EAGAIN))break;if(e<0||n>=64)return 4;
   if(a->best_effort_timestamp==AV_NOPTS_VALUE||(n && a->best_effort_timestamp<=prev))monotone=0;
   prev=a->best_effort_timestamp; work[n++]=pending;sum+=pending;pending=0;
   for(int y=0;y<a->height;y+=31)for(int x=0;x<a->width;x+=29){fingerprint^=a->data[0][y*a->linesize[0]+x*(1+(a->format==AV_PIX_FMT_YUV420P10LE))];fingerprint*=1099511628211ULL;}av_frame_unref(a);
  }
 }while(!drain);
 if(!n)return 4;qsort(work,n,sizeof(work[0]),cmp);
 printf("frames=%d monotone=%d sample_hash=%016" PRIx64 " cpu_total_ms=%.3f frame_p50_ms=%.3f frame_p95_ms=%.3f frame_max_ms=%.3f\n",n,monotone,fingerprint,sum,work[(n-1)/2],work[(95*n+99)/100-1],work[n-1]);
 avcodec_free_context(&c);av_frame_free(&a);av_packet_free(&p);avformat_close_input(&f);return n==24&&monotone?0:5;
}
