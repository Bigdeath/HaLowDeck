#ifndef JW_H264_RTP_H
#define JW_H264_RTP_H
#include <stddef.h>
#include <stdint.h>

/* A bounded RFC 6184 receiver for non-interleaved H.264 RTP packets.
 * It produces complete Annex-B access units and never modifies a stock feed.
 * The caller owns the working buffer and must consume emitted bytes immediately. */
typedef struct {
    uint8_t *buf;
    size_t cap, len;
    uint32_t ssrc, ts;
    uint16_t seq;
    unsigned started:1, have_packet:1, fu:1, bad:1, idr:1, sps:1, pps:1, ready:1;
    unsigned fu_type;
    uint8_t seed_sps[1024],seed_pps[1024]; size_t seed_sps_len,seed_pps_len;
} jw_h264_rtp;

typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t timestamp;
    int keyframe;
} jw_h264_frame;

void jw_h264_reset(jw_h264_rtp *r, uint8_t *buffer, size_t capacity);
/* Optional SDP-provided SPS/PPS for senders using out-of-band parameter sets. */
int jw_h264_seed(jw_h264_rtp *r,const uint8_t *sps,size_t ns,const uint8_t *pps,size_t np);
/* 1 = complete validated AU, 0 = wait/drop, -1 = malformed RTP.
 * After a gap or stream change, wait for a new IDR. */
int jw_h264_packet(jw_h264_rtp *r, const uint8_t *packet, size_t length, jw_h264_frame *out);
#endif
