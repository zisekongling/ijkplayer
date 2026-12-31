/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef IJK_AVC_RESOLUTION_PROBE_H
#define IJK_AVC_RESOLUTION_PROBE_H
#include <limits.h>
#include <string.h>
#include "libavcodec/avcodec.h"
#include "libavutil/common.h"

/* Called for H.264 packets carrying NEW_EXTRADATA only. Ownership of
 * current remains unchanged on errors or when the geometry is unchanged.
 * Positive return: a complete replacement has already been installed. */
static int ijk_probe_avc_resolution(AVCodecParameters *current, const AVCodec *codec,
                                    AVPacket *packet, const uint8_t *extra, int extra_size)
{
    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    AVFrame *frame = NULL;
    AVCodecParameters *replacement = NULL;
    int ret, got_frame;
    if (!ctx)
        return AVERROR(ENOMEM);
    ret = avcodec_parameters_to_context(ctx, current);
    if (ret < 0)
        goto out;
    av_freep(&ctx->extradata);
    ctx->extradata_size = 0;
    if (extra_size < 7 || extra_size > INT_MAX - AV_INPUT_BUFFER_PADDING_SIZE || !extra) {
        ret = AVERROR_INVALIDDATA;
        goto out;
    }
    ctx->extradata = av_mallocz((size_t)extra_size + AV_INPUT_BUFFER_PADDING_SIZE);
    frame = av_frame_alloc();
    if (!ctx->extradata || !frame) {
        ret = AVERROR(ENOMEM);
        goto out;
    }
    memcpy(ctx->extradata, extra, extra_size);
    ctx->extradata_size = extra_size;
    ctx->thread_count = 1;
    ret = avcodec_open2(ctx, codec, NULL);
    if (ret < 0)
        goto out;
    ret = avcodec_decode_video2(ctx, frame, &got_frame, packet);
    if (ret < 0)
        goto out;
    ret = 0;
    if (ctx->width > 0 && ctx->height > 0 &&
        (current->width != ctx->width || current->height != ctx->height)) {
        replacement = avcodec_parameters_alloc();
        if (!replacement) {
            ret = AVERROR(ENOMEM);
            goto out;
        }
        ret = avcodec_parameters_from_context(replacement, ctx);
        if (ret < 0)
            goto out;
        /* Keep the session allocation stable. The input thread owns these
         * members; the output thread reads only the published geometry. */
        FFSWAP(AVCodecParameters, *current, *replacement);
        ret = 1;
    }
out:
    avcodec_parameters_free(&replacement);
    av_frame_free(&frame);
    avcodec_free_context(&ctx);
    return ret;
}
/* No pointers into codecpar: old queued output must not observe the next
 * configuration before configure/reconfigure actually publishes it. The two
 * asynchronous callers already hold acodec_mutex; the other loop is serial. */
typedef struct IJKFrameGeometry {
    int width, height;
    AVRational sar;
} IJKFrameGeometry;
static inline IJKFrameGeometry ijk_frame_geometry(const AVCodecParameters *par, int rotation)
{
    const int rotated = rotation == 90 || rotation == 270;
    IJKFrameGeometry g = { rotated ? par->height : par->width,
                           rotated ? par->width : par->height, par->sample_aspect_ratio };
    return g;
}
#endif
