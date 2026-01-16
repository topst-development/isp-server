#define _GNU_SOURCE

#include <fcntl.h>
#include <linux/videodev2.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <pthread.h>

#include "main.h"

// Capture thread
void *capture_thread(void *args) {
  pthread_setname_np(pthread_self(), "capture_thread");

  struct video_ctx *ctx = (struct video_ctx *)args;
  int fd = ctx->fd;
  struct buffer *buffers = ctx->buffers;
  struct frame_queue *queue = ctx->queue;
  int width = ctx->width;
  int height = ctx->height;

  struct v4l2_buffer buf;
  struct v4l2_plane planes[1];
  struct pollfd fds;

  memset(&buf, 0, sizeof(buf));
  memset(&planes, 0, sizeof(planes));

  buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
  buf.memory = V4L2_MEMORY_MMAP;
  buf.m.planes = planes;
  buf.length = 1;

  fds.fd = fd;
  fds.events = POLLIN;

  for (;;) {
    // Wait for data to be ready
    int ret = poll(&fds, 1, -1); // Infinite timeout
    if (ret == -1) {
      perror("Poll failed");
      break;
    }

    if (fds.revents & POLLIN) {
      if (ioctl(fd, VIDIOC_DQBUF, &buf) == -1) {
        perror("Failed to dequeue buffer");
        continue;
      }

      enqueue_frame(queue, buffers[buf.index].start, width, height);

      if (ioctl(fd, VIDIOC_QBUF, &buf) == -1) {
        perror("Failed to queue buffer");
        break;
      }
    }
  }

  return NULL;
}

int open_video(const char *video, int width, int height,
               struct buffer buffers[], int buffer_count) {
  int fd = open(video, O_RDWR | O_NONBLOCK);
  if (fd == -1) {
    perror("Failed to open device");
    return -1;
  }

  struct v4l2_capability cap;
  if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == -1) {
    perror("Failed to get device capabilities");
    close(fd);
    return -1;
  }

  if (!(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE_MPLANE) ||
      !(cap.capabilities & V4L2_CAP_STREAMING)) {
    fprintf(stderr, "Device does not support required capabilities\n");
    close(fd);
    return -1;
  }

  struct v4l2_format fmt;
  memset(&fmt, 0, sizeof(fmt));
  fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
  fmt.fmt.pix_mp.width = width;
  fmt.fmt.pix_mp.height = height;
  fmt.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_RGB32;
  fmt.fmt.pix_mp.field = V4L2_FIELD_ANY;

  if (ioctl(fd, VIDIOC_S_FMT, &fmt) == -1) {
    perror("Failed to set format");
    close(fd);
    return -1;
  }

  struct v4l2_requestbuffers reqbuf;
  memset(&reqbuf, 0, sizeof(reqbuf));
  reqbuf.count = buffer_count;
  reqbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
  reqbuf.memory = V4L2_MEMORY_MMAP;

  if (ioctl(fd, VIDIOC_REQBUFS, &reqbuf) == -1) {
    perror("Failed to request buffers");
    close(fd);
    return -1;
  }

  for (int i = 0; i < buffer_count; i++) {
    struct v4l2_buffer buf;
    struct v4l2_plane planes[1];
    memset(&buf, 0, sizeof(buf));
    memset(&planes, 0, sizeof(planes));

    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = i;
    buf.m.planes = planes;
    buf.length = 1;

    if (ioctl(fd, VIDIOC_QUERYBUF, &buf) == -1) {
      perror("Failed to query buffer");
      close(fd);
      return -1;
    }

    buffers[i].length = buf.m.planes[0].length;
    buffers[i].start =
        mmap(NULL, buf.m.planes[0].length, PROT_READ | PROT_WRITE, MAP_SHARED,
             fd, buf.m.planes[0].m.mem_offset);
    if (buffers[i].start == MAP_FAILED) {
      perror("Failed to mmap buffer");
      close(fd);
      return -1;
    }
  }

  for (int i = 0; i < buffer_count; i++) {
    struct v4l2_buffer buf;
    struct v4l2_plane planes[1];
    memset(&buf, 0, sizeof(buf));
    memset(&planes, 0, sizeof(planes));

    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = i;
    buf.m.planes = planes;
    buf.length = 1;

    if (ioctl(fd, VIDIOC_QBUF, &buf) == -1) {
      perror("Failed to queue buffer");
      close(fd);
      return -1;
    }
  }

  enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
  if (ioctl(fd, VIDIOC_STREAMON, &type) == -1) {
    perror("Failed to start streaming");
    close(fd);
    return -1;
  }

  return fd;
}

void close_video(int fd, struct buffer buffers[], int buffer_count) {
  enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
  if (ioctl(fd, VIDIOC_STREAMOFF, &type) == -1) {
    perror("Failed to stop streaming");
  }

  for (int i = 0; i < buffer_count; i++) {
    munmap(buffers[i].start, buffers[i].length);
  }

  close(fd);
}
