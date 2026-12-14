/* menu_video.c -- looping video + audio playback for the launcher menu (ffmpeg)
 *
 * Each MenuVideo decodes on its own worker thread. Video frames are paced by
 * their timestamps and handed to the render thread; audio is resampled to
 * 48 kHz stereo S16 and pushed into a ring buffer that one shared SDL audio
 * device mixes from, with a per-video volume that glides to its target.
 *
 * This software may be modified and distributed under the terms
 * of the MIT license.  See the LICENSE file for details.
 */

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/log.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

#include "menu_video.h"

#define LATE_RESYNC_MS 250
#define WORKER_STACK (1024 * 1024)

#define AUDIO_RATE 48000
#define AUDIO_CHANNELS 2
#define AUDIO_RING_FRAMES (AUDIO_RATE * 2)  // two seconds of stereo frames
#define AUDIO_LEAD_MS 120                   // audio is queued this far ahead of its timestamp
#define MASTER_VOLUME 0.85f
#define VOLUME_GLIDE_SECONDS 0.25f

// ---------------------------------------------------------------- audio mixer

#define MAX_VOICES 4

static struct {
  SDL_AudioDeviceID dev;
  int refs;
  MenuVideo *voices[MAX_VOICES];
  pthread_mutex_t mu; // guards the voices[] list, never held across decode work
} mixer = { .mu = PTHREAD_MUTEX_INITIALIZER };

struct MenuVideo {
  SDL_Renderer *ren;

  pthread_t thread;
  int running;
  volatile int stop;
  char path[512];

  // newest decoded frame, tightly packed I420 (Y, then U, then V)
  pthread_mutex_t mu;
  uint8_t *buf;
  size_t cap;
  int w, h;
  int serial, uploaded;
  int have_frame;

  SDL_Texture *tex;
  int tex_w, tex_h;

  // audio: single producer (worker) / single consumer (SDL audio callback)
  int16_t *ring; // AUDIO_RING_FRAMES stereo frames, NULL when audio is unavailable
  volatile uint32_t wpos, rpos;
  volatile int flush;      // consumer drops everything queued when set
  volatile float vol_target;
  float vol_cur;           // touched only by the audio callback
};

static void mix_callback(void *ud, Uint8 *stream, int len) {
  (void)ud;
  int16_t *out = (int16_t *)stream;
  int frames = len / (int)(sizeof(int16_t) * AUDIO_CHANNELS);
  static int32_t acc[2048 * AUDIO_CHANNELS];
  if (frames > 2048)
    frames = 2048;
  memset(acc, 0, (size_t)frames * AUDIO_CHANNELS * sizeof(int32_t));

  pthread_mutex_lock(&mixer.mu);
  for (int v = 0; v < MAX_VOICES; v++) {
    MenuVideo *mv = mixer.voices[v];
    if (!mv || !mv->ring)
      continue;
    if (mv->flush) {
      mv->rpos = __atomic_load_n(&mv->wpos, __ATOMIC_ACQUIRE);
      mv->flush = 0;
    }
    uint32_t r = mv->rpos;
    uint32_t w = __atomic_load_n(&mv->wpos, __ATOMIC_ACQUIRE);
    float target = mv->vol_target * MASTER_VOLUME;
    float cur = mv->vol_cur;
    float step = 1.0f / (VOLUME_GLIDE_SECONDS * AUDIO_RATE);
    for (int i = 0; i < frames; i++) {
      if (cur < target)
        cur = cur + step > target ? target : cur + step;
      else if (cur > target)
        cur = cur - step < target ? target : cur - step;
      if (r == w)
        continue; // underrun: silence, keep the gain moving
      const int16_t *s = &mv->ring[(size_t)(r % AUDIO_RING_FRAMES) * AUDIO_CHANNELS];
      acc[i * 2] += (int32_t)(s[0] * cur);
      acc[i * 2 + 1] += (int32_t)(s[1] * cur);
      r++;
    }
    mv->vol_cur = cur;
    __atomic_store_n(&mv->rpos, r, __ATOMIC_RELEASE);
  }
  pthread_mutex_unlock(&mixer.mu);

  for (int i = 0; i < frames * AUDIO_CHANNELS; i++) {
    int32_t x = acc[i];
    out[i] = (int16_t)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x));
  }
  if (len > frames * (int)(sizeof(int16_t) * AUDIO_CHANNELS))
    memset(stream + frames * sizeof(int16_t) * AUDIO_CHANNELS, 0,
           len - frames * sizeof(int16_t) * AUDIO_CHANNELS);
}

static void mixer_attach(MenuVideo *mv) {
  pthread_mutex_lock(&mixer.mu);
  if (mixer.refs == 0) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
      SDL_AudioSpec want, have;
      SDL_zero(want);
      want.freq = AUDIO_RATE;
      want.format = AUDIO_S16SYS;
      want.channels = AUDIO_CHANNELS;
      want.samples = 1024;
      want.callback = mix_callback;
      mixer.dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
      if (mixer.dev) {
        if (have.freq != AUDIO_RATE || have.format != AUDIO_S16SYS || have.channels != AUDIO_CHANNELS) {
          SDL_CloseAudioDevice(mixer.dev); // not the format we mix in: run silent rather than garbled
          mixer.dev = 0;
        } else {
          SDL_PauseAudioDevice(mixer.dev, 0);
        }
      }
    }
  }
  mixer.refs++;
  if (mixer.dev) {
    mv->ring = calloc((size_t)AUDIO_RING_FRAMES * AUDIO_CHANNELS, sizeof(int16_t));
    for (int v = 0; mv->ring && v < MAX_VOICES; v++) {
      if (!mixer.voices[v]) {
        mixer.voices[v] = mv;
        break;
      }
    }
  }
  pthread_mutex_unlock(&mixer.mu);
}

static void mixer_detach(MenuVideo *mv) {
  SDL_AudioDeviceID dev_to_close = 0;
  pthread_mutex_lock(&mixer.mu);
  for (int v = 0; v < MAX_VOICES; v++) {
    if (mixer.voices[v] == mv)
      mixer.voices[v] = NULL;
  }
  if (--mixer.refs == 0) {
    dev_to_close = mixer.dev;
    mixer.dev = 0;
  }
  pthread_mutex_unlock(&mixer.mu);
  if (dev_to_close) {
    SDL_CloseAudioDevice(dev_to_close);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
  free(mv->ring);
  mv->ring = NULL;
}

static void ring_write(MenuVideo *mv, const int16_t *src, int frames) {
  uint32_t w = mv->wpos;
  uint32_t r = __atomic_load_n(&mv->rpos, __ATOMIC_ACQUIRE);
  uint32_t space = AUDIO_RING_FRAMES - (w - r);
  if ((uint32_t)frames > space)
    frames = (int)space; // consumer is far behind: drop the tail rather than block
  for (int i = 0; i < frames; i++) {
    int16_t *d = &mv->ring[(size_t)((w + i) % AUDIO_RING_FRAMES) * AUDIO_CHANNELS];
    d[0] = src[i * 2];
    d[1] = src[i * 2 + 1];
  }
  __atomic_store_n(&mv->wpos, w + frames, __ATOMIC_RELEASE);
}

// ---------------------------------------------------------------- video frames

static void publish_frame(MenuVideo *mv, const AVFrame *fr, struct SwsContext **sws) {
  int w = fr->width, h = fr->height;
  int cw = (w + 1) / 2, ch = (h + 1) / 2;
  size_t need = (size_t)w * h + 2 * (size_t)cw * ch;

  pthread_mutex_lock(&mv->mu);
  if (need > mv->cap) {
    uint8_t *nb = realloc(mv->buf, need);
    if (!nb) {
      pthread_mutex_unlock(&mv->mu);
      return;
    }
    mv->buf = nb;
    mv->cap = need;
  }
  uint8_t *dst[4] = { mv->buf, mv->buf + (size_t)w * h, mv->buf + (size_t)w * h + (size_t)cw * ch, NULL };
  int dst_stride[4] = { w, cw, cw, 0 };

  if (fr->format == AV_PIX_FMT_YUV420P || fr->format == AV_PIX_FMT_YUVJ420P) {
    for (int y = 0; y < h; y++)
      memcpy(dst[0] + (size_t)y * w, fr->data[0] + (size_t)y * fr->linesize[0], w);
    for (int y = 0; y < ch; y++) {
      memcpy(dst[1] + (size_t)y * cw, fr->data[1] + (size_t)y * fr->linesize[1], cw);
      memcpy(dst[2] + (size_t)y * cw, fr->data[2] + (size_t)y * fr->linesize[2], cw);
    }
  } else {
    *sws = sws_getCachedContext(*sws, w, h, fr->format, w, h, AV_PIX_FMT_YUV420P,
                                SWS_BILINEAR, NULL, NULL, NULL);
    if (!*sws) {
      pthread_mutex_unlock(&mv->mu);
      return;
    }
    sws_scale(*sws, (const uint8_t *const *)fr->data, fr->linesize, 0, h, dst, dst_stride);
  }

  mv->w = w;
  mv->h = h;
  mv->serial++;
  mv->have_frame = 1;
  pthread_mutex_unlock(&mv->mu);
}

// ---------------------------------------------------------------- worker

typedef struct {
  MenuVideo *mv;
  AVFormatContext *fmt;
  int vstream, astream;
  AVCodecContext *vdec, *adec;
  AVFrame *fr;
  AVPacket *pkt;
  struct SwsContext *sws;
  SwrContext *swr;
  int16_t *pcm;      // resample output scratch
  int pcm_cap;       // in frames
  volatile int64_t base_ms; // wall time at which stream time 0 plays (-1: unset)

  // audio packets are handed to a second thread: the file stores audio about a
  // second ahead of the video, and each stream has to wait for its own clock
  pthread_t athread;
  int athread_running;
  pthread_mutex_t qmu;
  struct PktNode *qhead, *qtail;
  volatile int abusy;
  volatile int aquit;
} Job;

typedef struct PktNode {
  AVPacket *pkt;
  struct PktNode *next;
} PktNode;

static int64_t wall_ms(void) { return (int64_t)SDL_GetTicks(); }

// Sleeps until `due` (wall ms). Returns 0 if stopped meanwhile.
static int wait_until(MenuVideo *mv, int64_t due) {
  int64_t now;
  while (!mv->stop && (now = wall_ms()) < due) {
    int64_t d = due - now;
    SDL_Delay(d > 4 ? 4 : (Uint32)d);
  }
  return !mv->stop;
}

static void handle_video_frame(Job *j) {
  MenuVideo *mv = j->mv;
  int64_t pts = j->fr->best_effort_timestamp;
  if (pts != AV_NOPTS_VALUE) {
    int64_t pts_ms = av_rescale_q(pts, j->fmt->streams[j->vstream]->time_base, (AVRational){ 1, 1000 });
    int64_t now = wall_ms();
    int64_t base = __atomic_load_n(&j->base_ms, __ATOMIC_ACQUIRE);
    if (base < 0 || now - (base + pts_ms) > LATE_RESYNC_MS) {
      base = now - pts_ms;
      __atomic_store_n(&j->base_ms, base, __ATOMIC_RELEASE);
    }
    if (!wait_until(mv, base + pts_ms))
      return;
  }
  publish_frame(mv, j->fr, &j->sws);
}

static void handle_audio_frame(Job *j, AVFrame *fr) {
  MenuVideo *mv = j->mv;
  if (!mv->ring || !j->swr)
    return;
  // the stream clock starts when the first video frame is shown
  int64_t base = -1;
  while (!mv->stop && (base = __atomic_load_n(&j->base_ms, __ATOMIC_ACQUIRE)) < 0)
    SDL_Delay(2);
  if (mv->stop)
    return;
  int64_t pts = fr->best_effort_timestamp;
  if (pts != AV_NOPTS_VALUE) {
    int64_t pts_ms = av_rescale_q(pts, j->fmt->streams[j->astream]->time_base, (AVRational){ 1, 1000 });
    if (!wait_until(mv, base + pts_ms - AUDIO_LEAD_MS))
      return;
  }
  int need = swr_get_out_samples(j->swr, fr->nb_samples);
  if (need > j->pcm_cap) {
    int16_t *np = realloc(j->pcm, (size_t)need * AUDIO_CHANNELS * sizeof(int16_t));
    if (!np)
      return;
    j->pcm = np;
    j->pcm_cap = need;
  }
  uint8_t *out[1] = { (uint8_t *)j->pcm };
  int got = swr_convert(j->swr, out, j->pcm_cap, (const uint8_t **)fr->extended_data, fr->nb_samples);
  if (got > 0)
    ring_write(mv, j->pcm, got);
}

static void drain_video(Job *j) {
  while (!j->mv->stop && avcodec_receive_frame(j->vdec, j->fr) == 0) {
    handle_video_frame(j);
    av_frame_unref(j->fr);
  }
}

static void queue_push(Job *j, AVPacket *src) {
  PktNode *n = malloc(sizeof(*n));
  AVPacket *c = av_packet_clone(src);
  if (!n || !c) {
    free(n);
    av_packet_free(&c);
    return;
  }
  n->pkt = c;
  n->next = NULL;
  pthread_mutex_lock(&j->qmu);
  if (j->qtail)
    j->qtail->next = n;
  else
    j->qhead = n;
  j->qtail = n;
  pthread_mutex_unlock(&j->qmu);
}

static AVPacket *queue_pop(Job *j) {
  AVPacket *pkt = NULL;
  pthread_mutex_lock(&j->qmu);
  PktNode *n = j->qhead;
  if (n) {
    j->qhead = n->next;
    if (!j->qhead)
      j->qtail = NULL;
    pkt = n->pkt;
    free(n);
    j->abusy = 1;
  }
  pthread_mutex_unlock(&j->qmu);
  return pkt;
}

static int queue_empty(Job *j) {
  pthread_mutex_lock(&j->qmu);
  int e = j->qhead == NULL && !j->abusy;
  pthread_mutex_unlock(&j->qmu);
  return e;
}

static void queue_clear(Job *j) {
  AVPacket *p;
  while ((p = queue_pop(j)))
    av_packet_free(&p);
  j->abusy = 0;
}

static void *audio_thread(void *arg) {
  Job *j = arg;
  AVFrame *fr = av_frame_alloc();
  if (!fr)
    return NULL;
  while (!j->mv->stop) {
    AVPacket *pkt = queue_pop(j);
    if (!pkt) {
      if (j->aquit)
        break;
      SDL_Delay(3);
      continue;
    }
    if (avcodec_send_packet(j->adec, pkt) >= 0) {
      while (!j->mv->stop && avcodec_receive_frame(j->adec, fr) == 0) {
        handle_audio_frame(j, fr);
        av_frame_unref(fr);
      }
    }
    av_packet_free(&pkt);
    j->abusy = 0;
  }
  av_frame_free(&fr);
  return NULL;
}

// Plays the file once through; returns 1 to loop again, 0 to quit.
static int play_once(Job *j) {
  MenuVideo *mv = j->mv;
  int got_video = 0;
  __atomic_store_n(&j->base_ms, -1, __ATOMIC_RELEASE);

  while (!mv->stop) {
    int r = av_read_frame(j->fmt, j->pkt);
    if (r < 0) {
      avcodec_send_packet(j->vdec, NULL);
      drain_video(j);
      avcodec_flush_buffers(j->vdec);
      break;
    }
    if (j->pkt->stream_index == j->vstream) {
      if (avcodec_send_packet(j->vdec, j->pkt) >= 0) {
        got_video = 1;
        drain_video(j);
      }
    } else if (j->adec && j->pkt->stream_index == j->astream) {
      queue_push(j, j->pkt);
    }
    av_packet_unref(j->pkt);
  }

  if (mv->stop || !got_video)
    return 0; // stopped, or nothing decodable: don't spin

  // let the audio tail play out before the clock restarts for the next loop
  int64_t deadline = wall_ms() + 3000;
  while (!mv->stop && !queue_empty(j) && wall_ms() < deadline)
    SDL_Delay(5);
  if (j->adec)
    avcodec_flush_buffers(j->adec);
  return av_seek_frame(j->fmt, j->vstream, 0, AVSEEK_FLAG_BACKWARD) >= 0;
}

static void *worker(void *arg) {
  Job j;
  memset(&j, 0, sizeof(j));
  j.mv = arg;
  j.vstream = j.astream = -1;
  j.base_ms = -1;
  pthread_mutex_init(&j.qmu, NULL);
  MenuVideo *mv = j.mv;

  if (avformat_open_input(&j.fmt, mv->path, NULL, NULL) < 0)
    goto out;
  if (avformat_find_stream_info(j.fmt, NULL) < 0)
    goto out;

  const AVCodec *vcodec = NULL;
  j.vstream = av_find_best_stream(j.fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &vcodec, 0);
  if (j.vstream < 0 || !vcodec)
    goto out;
  j.vdec = avcodec_alloc_context3(vcodec);
  if (!j.vdec)
    goto out;
  avcodec_parameters_to_context(j.vdec, j.fmt->streams[j.vstream]->codecpar);
  j.vdec->thread_count = 2;
  if (avcodec_open2(j.vdec, vcodec, NULL) < 0)
    goto out;

  // audio is optional: any failure here just leaves the video silent
  if (mv->ring) {
    const AVCodec *acodec = NULL;
    j.astream = av_find_best_stream(j.fmt, AVMEDIA_TYPE_AUDIO, -1, j.vstream, &acodec, 0);
    if (j.astream >= 0 && acodec) {
      j.adec = avcodec_alloc_context3(acodec);
      if (j.adec) {
        avcodec_parameters_to_context(j.adec, j.fmt->streams[j.astream]->codecpar);
        if (avcodec_open2(j.adec, acodec, NULL) < 0) {
          avcodec_free_context(&j.adec);
        } else {
          AVChannelLayout out_layout;
          av_channel_layout_default(&out_layout, AUDIO_CHANNELS);
          AVChannelLayout in_layout = j.adec->ch_layout;
          if (in_layout.nb_channels == 0)
            av_channel_layout_default(&in_layout, 2);
          if (swr_alloc_set_opts2(&j.swr, &out_layout, AV_SAMPLE_FMT_S16, AUDIO_RATE,
                                  &in_layout, j.adec->sample_fmt, j.adec->sample_rate, 0, NULL) < 0 ||
              swr_init(j.swr) < 0) {
            swr_free(&j.swr);
            avcodec_free_context(&j.adec);
          }
        }
      }
    }
  }

  j.fr = av_frame_alloc();
  j.pkt = av_packet_alloc();
  if (!j.fr || !j.pkt)
    goto out;

  if (j.adec) {
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, WORKER_STACK);
    if (pthread_create(&j.athread, &at, audio_thread, &j) == 0)
      j.athread_running = 1;
    pthread_attr_destroy(&at);
  }

  while (play_once(&j))
    ;

out:
  j.aquit = 1;
  if (j.athread_running)
    pthread_join(j.athread, NULL);
  queue_clear(&j);
  pthread_mutex_destroy(&j.qmu);
  if (j.swr)
    swr_free(&j.swr);
  free(j.pcm);
  if (j.sws)
    sws_freeContext(j.sws);
  if (j.pkt)
    av_packet_free(&j.pkt);
  if (j.fr)
    av_frame_free(&j.fr);
  if (j.adec)
    avcodec_free_context(&j.adec);
  if (j.vdec)
    avcodec_free_context(&j.vdec);
  if (j.fmt)
    avformat_close_input(&j.fmt);
  return NULL;
}

// ---------------------------------------------------------------- public API

MenuVideo *menu_video_create(SDL_Renderer *ren) {
  MenuVideo *mv = calloc(1, sizeof(*mv));
  if (!mv)
    return NULL;
  av_log_set_level(AV_LOG_QUIET); // the WMV decoder logs harmless warnings on every frame
  mv->ren = ren;
  mv->vol_target = 1.0f;
  pthread_mutex_init(&mv->mu, NULL);
  mixer_attach(mv);
  return mv;
}

void menu_video_set_volume(MenuVideo *mv, float volume) {
  if (!mv)
    return;
  mv->vol_target = volume < 0.0f ? 0.0f : (volume > 1.0f ? 1.0f : volume);
}

void menu_video_stop(MenuVideo *mv) {
  if (!mv)
    return;
  if (mv->running) {
    mv->stop = 1;
    pthread_join(mv->thread, NULL);
    mv->running = 0;
  }
  mv->flush = 1; // silence whatever audio was still queued
  pthread_mutex_lock(&mv->mu);
  mv->have_frame = 0;
  pthread_mutex_unlock(&mv->mu);
}

void menu_video_play(MenuVideo *mv, const char *path) {
  if (!mv)
    return;
  menu_video_stop(mv);
  snprintf(mv->path, sizeof(mv->path), "%s", path);
  mv->stop = 0;

  pthread_attr_t at;
  pthread_attr_init(&at);
  pthread_attr_setstacksize(&at, WORKER_STACK);
  if (pthread_create(&mv->thread, &at, worker, mv) == 0)
    mv->running = 1;
  pthread_attr_destroy(&at);
}

SDL_Texture *menu_video_texture(MenuVideo *mv) {
  if (!mv)
    return NULL;
  SDL_Texture *out = NULL;

  pthread_mutex_lock(&mv->mu);
  if (mv->have_frame) {
    if (!mv->tex || mv->tex_w != mv->w || mv->tex_h != mv->h) {
      if (mv->tex)
        SDL_DestroyTexture(mv->tex);
      mv->tex = SDL_CreateTexture(mv->ren, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING,
                                  mv->w, mv->h);
      mv->tex_w = mv->w;
      mv->tex_h = mv->h;
      mv->uploaded = 0;
    }
    if (mv->tex) {
      if (mv->uploaded != mv->serial) {
        int cw = (mv->w + 1) / 2, ch = (mv->h + 1) / 2;
        const uint8_t *y = mv->buf;
        const uint8_t *u = y + (size_t)mv->w * mv->h;
        const uint8_t *v = u + (size_t)cw * ch;
        SDL_UpdateYUVTexture(mv->tex, NULL, y, mv->w, u, cw, v, cw);
        mv->uploaded = mv->serial;
      }
      out = mv->tex;
    }
  }
  pthread_mutex_unlock(&mv->mu);
  return out;
}

void menu_video_destroy(MenuVideo *mv) {
  if (!mv)
    return;
  menu_video_stop(mv);
  mixer_detach(mv);
  if (mv->tex)
    SDL_DestroyTexture(mv->tex);
  free(mv->buf);
  pthread_mutex_destroy(&mv->mu);
  free(mv);
}
