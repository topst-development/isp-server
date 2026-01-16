#ifndef _MAIN_H
#define _MAIN_H

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HTTP_PORT 8000
#define MAX_EVENTS 10

#define DEFAULT_BASE_ADDR 0x16080000
#define MAX_OFFSET 0xFFFF

#define VIDEO_DEVICE "/dev/video2"
#define VIDEO_WIDTH 800
#define VIDEO_HEIGHT 640
#define VIDEO_BUFFER_COUNT 4

#define MAX_QUEUE_SIZE 10

struct buffer {
  void *start;
  size_t length;
};

struct frame_queue {
  uint8_t *data[MAX_QUEUE_SIZE];
  int front, rear, size;
  pthread_mutex_t mutex;
  pthread_cond_t cond;
};

struct video_ctx {
  int fd;
  struct buffer *buffers;
  int width;
  int height;
  struct frame_queue *queue;

  // http - streaming
  int client_fd;
  FILE *client_stream;
};

/* PNG */
void generate_png_header(uint8_t *header, int width, int height);
unsigned long generate_png_data(uint8_t *rgb_data, int width, int height,
                                uint8_t *output);

/* Video */
void *capture_thread(void *args);
int open_video(const char *video, int width, int height,
               struct buffer buffers[], int buffer_count);
void close_video(int fd, struct buffer buffers[], int buffer_count);

/* Video Context */
int init_video();
struct video_ctx *get_video_context();
void stop_video();

/* Frame Queue */
void enqueue_frame(struct frame_queue *queue, uint8_t *argb, int width,
                   int height);
uint8_t *dequeue_frame(struct frame_queue *queue);

void convert_argb_to_rgb(const uint8_t *argb, uint8_t *row_data, int width,
                         int height);

/* Socket */
int open_server(int port);
void set_nonblocking(int fd);
void fast_socket(int fd);
void reduce_socket_buf(int fd);

/* Mem */
int open_memory(uint32_t base_addr, size_t num_pages);
uint32_t read_memory(uint32_t offset);
void write_memory(uint32_t offset, uint32_t value);
void update_memory(uint32_t offset, uint32_t value, uint32_t mask);
void dump_memory(uint32_t offset, size_t count, FILE *output);
void close_memory();

/* HTTP */
int handle_mem_access(const char *url, FILE *client_stream);
void handle_video(struct video_ctx *ctx);

int handle_save_isp_dump(FILE *client_stream, FILE *client_body, int content_length, const char *raw_header, int bytes_read);

void send_http_response(int fd, int code, const char *title, const char *body);

#ifdef __cplusplus
}
#endif

#endif // _MAIN_H
