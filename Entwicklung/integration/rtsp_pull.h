#ifndef JW_RTSP_PULL_H
#define JW_RTSP_PULL_H
#include "h264_rtp.h"
typedef int (*jw_rtsp_frame_cb)(const jw_h264_frame *frame, void *ctx);
/* Limit zero means until source disconnects or callback rejects a frame. */
int jw_rtsp_run(const char *url, unsigned long limit, jw_rtsp_frame_cb cb, void *ctx);
typedef int (*jw_rtsp_audio_cb)(const uint8_t *data,size_t length,uint32_t timestamp,void *ctx);
/* Optional PCMA/8000 mono track; never requests audio when audio_cb is NULL. */
int jw_rtsp_run_av_bounded(const char *url,unsigned long limit,jw_rtsp_frame_cb video_cb,jw_rtsp_audio_cb audio_cb,void *ctx,size_t au_limit);
int jw_rtsp_run_av(const char *url,unsigned long limit,jw_rtsp_frame_cb video_cb,jw_rtsp_audio_cb audio_cb,void *ctx);
#endif
