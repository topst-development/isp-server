#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "main.h"

// Queue operations
void enqueue_frame(struct frame_queue *queue, uint8_t *argb, int width,
                   int height) {
  pthread_mutex_lock(&queue->mutex);

  while (queue->size == MAX_QUEUE_SIZE) {
    pthread_cond_wait(&queue->cond, &queue->mutex);
  }

  int row_size = width * 3 + 1; // 1-byte filter + RGB data
  uint8_t *row_data = malloc(height * row_size);
  if (!row_data) {
    perror("Failed to allocate frame buffer");
    pthread_mutex_unlock(&queue->mutex);
    return;
  }

  convert_argb_to_rgb(argb, row_data, width, height);

  queue->data[queue->rear] = row_data;
  queue->rear = (queue->rear + 1) % MAX_QUEUE_SIZE;
  queue->size++;

  pthread_cond_signal(&queue->cond);
  pthread_mutex_unlock(&queue->mutex);
}

uint8_t *dequeue_frame(struct frame_queue *queue) {
  pthread_mutex_lock(&queue->mutex);

  while (queue->size == 0) {
    pthread_cond_wait(&queue->cond, &queue->mutex);
  }

  uint8_t *frame = queue->data[queue->front];
  queue->front = (queue->front + 1) % MAX_QUEUE_SIZE;
  queue->size--;

  pthread_cond_signal(&queue->cond);
  pthread_mutex_unlock(&queue->mutex);

  return frame;
}
