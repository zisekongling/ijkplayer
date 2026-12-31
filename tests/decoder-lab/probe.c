/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <stdio.h>
#include <stdlib.h>
#include "libavformat/avformat.h"
#include "ijkmedia/ijkplayer/android/pipeline/avc_resolution_probe.h"

static AVFormatContext *open_media(const char *p) {
    AVFormatContext *f=NULL;
    if(avformat_open_input(&f,p,NULL,NULL)<0 || avformat_find_stream_info(f,NULL)<0) exit(2);
    return f;
}
int main(int argc,char **argv) {
    if(argc!=4) return 2;
    AVFormatContext *a=open_media(argv[1]),*b=open_media(argv[2]);
    AVCodecParameters *cur=avcodec_parameters_alloc(), *next=b->streams[0]->codecpar;
    if (!cur || avcodec_parameters_copy(cur,a->streams[0]->codecpar)<0) return 2;
    AVPacket pkt={0};
    if(av_read_frame(b,&pkt)<0) return 2;
    int old_w=cur->width, old_h=cur->height;
    int ret=ijk_probe_avc_resolution(cur,avcodec_find_decoder(AV_CODEC_ID_H264),&pkt,next->extradata,next->extradata_size);
    int legacy=(old_w!=next->width && old_h!=next->height);
    printf("from=%dx%d to=%dx%d legacy=%d now=%d installed=%dx%d\n",old_w,old_h,next->width,next->height,legacy,ret,cur->width,cur->height);
    int ok=ret==atoi(argv[3]) && cur->width==next->width && cur->height==next->height;
    AVCodecParameters *saved=cur;
    int invalid=ijk_probe_avc_resolution(cur,avcodec_find_decoder(AV_CODEC_ID_H264),&pkt,NULL,0);
    if(invalid>=0 || cur!=saved) ok=0;
    avcodec_parameters_free(&cur); av_packet_unref(&pkt); avformat_close_input(&a); avformat_close_input(&b);
    return ok?0:1;
}
