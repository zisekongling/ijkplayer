#define _GNU_SOURCE
#include "libavformat/avformat.h"
#include "libavutil/adler32.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdatomic.h>
static double clk(clockid_t id){struct timespec t;clock_gettime(id,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static double cpu(void){return clk(CLOCK_PROCESS_CPUTIME_ID);}
static double wall(void){return clk(CLOCK_MONOTONIC);}
static atomic_int stop;static double load[2048],times[2048];static int nload,ntimes;
static int cmp(const void*a,const void*b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static void *monitor(void*unused){double c=cpu(),w=wall();struct timespec step={0,20000000};while(!atomic_load(&stop)&&nload<2048){nanosleep(&step,0);double nc=cpu(),nw=wall();if(!atomic_load(&stop))load[nload++]=100*(nc-c)/(nw-w);w=nw;c=nc;}return 0;}
int main(int argc,char**argv){
 if(argc<4)return 6;int threads=atoi(argv[2]),nr=atoi(argv[3]);int hash=argc>=5;pthread_t mon;pthread_create(&mon,0,monitor,0);double t=wall(),cc=cpu();AVAdler id=1;int active=-1,workers=-1;
 for(int k=0;k<nr;k++){AVFormatContext*f=0;AVPacket*p=av_packet_alloc();AVFrame*a=av_frame_alloc();if(avformat_open_input(&f,argv[1],0,0)<0||avformat_find_stream_info(f,0)<0)return 2;
 AVStream*s=f->streams[0];const AVCodec*d=avcodec_find_decoder(s->codecpar->codec_id);AVCodecContext*ctx=avcodec_alloc_context3(d);
 avcodec_parameters_to_context(ctx,s->codecpar);ctx->thread_count=threads;ctx->error_concealment=0;if(avcodec_open2(ctx,d,0)<0)return 3;active=ctx->active_thread_type;workers=ctx->thread_count;
 int drain=0,frames=0;int64_t prev=AV_NOPTS_VALUE;double st=cpu();
 do{int e=av_read_frame(f,p);if(e<0)drain=1;else if(p->stream_index){av_packet_unref(p);continue;}e=avcodec_send_packet(ctx,drain?NULL:p);av_packet_unref(p);if(e<0&&e!=AVERROR_EOF)return 4;
  while(1){e=avcodec_receive_frame(ctx,a);if(e==AVERROR_EOF||e==AVERROR(EAGAIN))break;if(e<0||ntimes>=2048||a->best_effort_timestamp==AV_NOPTS_VALUE||(frames&&a->best_effort_timestamp<=prev))return 4;prev=a->best_effort_timestamp;frames++;
   double en=cpu();times[ntimes++]=en-st;if(hash)for(int ch=0;ch<3;ch++){int h=a->height>>(ch!=0),b=(a->width>>(ch!=0))*(1+(a->format==AV_PIX_FMT_YUV420P10LE));for(int y=0;y<h;y++)id=av_adler32_update(id,a->data[ch]+y*a->linesize[ch],b);}av_frame_unref(a);st=cpu();}
 }while(!drain);
 if(frames!=24)return 5;av_frame_free(&a);av_packet_free(&p);avcodec_free_context(&ctx);avformat_close_input(&f);}
 double ms=wall()-t,cms=cpu()-cc;atomic_store(&stop,1);pthread_join(mon,0);qsort(load,nload,sizeof(double),cmp);qsort(times,ntimes,sizeof(double),cmp);
 printf("workers=%d type=%d frames=%d full_adler=%08" PRIx32 " wall_ms=%.2f fps=%.2f cpu_ms=%.2f frame_cpu95_ms=%.2f frame_cpu_max_ms=%.2f windows=%d cpu20_p95=%.2f cpu20_max=%.2f\n",workers,active,ntimes,id,ms,ntimes*1000./ms,cms,times[(ntimes*95+99)/100-1],times[ntimes-1],nload,nload?load[(nload*95+99)/100-1]:0.,nload?load[nload-1]:0.);return 0;
}
