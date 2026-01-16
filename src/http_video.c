#define _GNU_SOURCE

#include <netinet/tcp.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "main.h"

atomic_int is_streaming = 0;

static void *streaming_thread(void *args) {
  struct video_ctx *ctx = (struct video_ctx *)args;
  struct frame_queue *queue = ctx->queue;
  int width = ctx->width;
  int height = ctx->height;
  int client_fd = ctx->client_fd;
  FILE *client_stream = ctx->client_stream;

  uint8_t *png_data = NULL;
  uint8_t *row_data = NULL;

  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGPIPE);
  pthread_sigmask(SIG_BLOCK, &set, NULL);

  if (fprintf(
          client_stream,
          "HTTP/1.1 200 OK\r\n"
          "Access-Control-Allow-Origin: *\r\n"
          "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n") <
      0) {
    perror("Failed to write HTTP video headers");
    goto error_exit;
  }

  uint8_t png_header[33];
  generate_png_header(png_header, width, height);

  png_data = malloc(width * height * 3 * 2);
  if (!png_data) {
    perror("Failed to allocate PNG buffer");
    goto error_exit;
  }

  while (1) {
    row_data = dequeue_frame(queue);
    if (!row_data)
      goto error_exit;

    unsigned long png_size =
        generate_png_data(row_data, width, height, png_data + 33);
    memcpy(png_data, png_header, 33);

    if (fprintf(client_stream,
                "--frame\r\n"
                "Content-Type: image/png\r\n"
                "Content-Length: %lu\r\n\r\n",
                png_size + 33) < 0 ||
        fflush(client_stream) == EOF ||
        send(client_fd, png_data, 33 + png_size, MSG_ZEROCOPY) <
            33 + png_size) {
      perror("Client disconnected during streaming");
      goto error_exit;
    }

    free(row_data);
  }

error_exit:
  if (png_data)
    free(png_data);
  if (row_data)
    free(row_data);
  atomic_store(&is_streaming, 0);
  pthread_exit(NULL);
}

void handle_video(struct video_ctx *ctx) {
  int client_fd = ctx->client_fd;
  FILE *client_stream = ctx->client_stream;

  if (!atomic_compare_exchange_strong(&is_streaming, &(int){0}, 1)) {
    fprintf(client_stream, "HTTP/1.1 503 Service Unavailable\r\n\r\n");
    fclose(client_stream);
    close(client_fd);
    return;
  }

  atomic_store(&is_streaming, 1);

  pthread_t streaming_tid;
  if (pthread_create(&streaming_tid, NULL, streaming_thread, ctx) != 0) {
    atomic_store(&is_streaming, 0);

    perror("Failed to create stream thread");
    fclose(client_stream);
    close(client_fd);
    return;
  }

  pthread_detach(streaming_tid);
  return;
}
