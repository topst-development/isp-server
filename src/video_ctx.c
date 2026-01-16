#include <pthread.h>

#include "main.h"

static struct video_ctx ctx = {0};
static pthread_t capture_tid;

int init_video() {
  static struct buffer buffers[VIDEO_BUFFER_COUNT];
  int fd = open_video(VIDEO_DEVICE, VIDEO_WIDTH, VIDEO_HEIGHT, buffers,
                      VIDEO_BUFFER_COUNT);
  if (fd < 0)
    return -1;

  static struct frame_queue queue = {.front = 0, .rear = 0, .size = 0};
  pthread_mutex_init(&queue.mutex, NULL);
  pthread_cond_init(&queue.cond, NULL);

  ctx.fd = fd;
  ctx.buffers = buffers;
  ctx.width = VIDEO_WIDTH;
  ctx.height = VIDEO_HEIGHT;
  ctx.queue = &queue;

  pthread_create(&capture_tid, NULL, capture_thread, &ctx);
}

struct video_ctx *get_video_context() {
  return &ctx;
}

void stop_video() {
  if (capture_tid)
    pthread_join(capture_tid, NULL);

  if (ctx.fd)
    close_video(ctx.fd, ctx.buffers, VIDEO_BUFFER_COUNT);

  struct frame_queue *queue = ctx.queue;
  if (queue) {
    pthread_mutex_destroy(&queue->mutex);
    pthread_cond_destroy(&queue->cond);
  }
}
