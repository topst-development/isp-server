#define _GNU_SOURCE

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "main.h"

#define MAX_FRAME_SIZE(width, height) ((width) * (height)*4)

int open_video(const char *video, int width, int height,
               struct buffer buffers[], int buffer_count) {

  return 0;
}

void close_video(int fd, struct buffer buffers[], int buffer_count) {}

void *capture_thread(void *args) {
  struct video_ctx *ctx = (struct video_ctx *)args;
  struct buffer *buffers = ctx->buffers;
  struct frame_queue *queue = ctx->queue;
  int width = ctx->width;
  int height = ctx->height;
  size_t frame_size = MAX_FRAME_SIZE(width, height);

  srand(time(NULL));

  pthread_setname_np(pthread_self(), "capture_thread");

  while (1) {
    for (int i = 0; i < MAX_QUEUE_SIZE; i++) {
      uint8_t *frame = (uint8_t *)malloc(frame_size);
      if (!frame) {
        fprintf(stderr, "Failed to allocate frame\n");
        continue;
      }

      for (size_t j = 0; j < frame_size; j++) {
        frame[j] = rand() % 256;
      }

      enqueue_frame(queue, frame, width, height);
    }

    usleep(33333);
  }

  return NULL;
}
