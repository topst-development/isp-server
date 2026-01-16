#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "main.h"

int open_server(int port) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd == -1) {
    perror("Failed to create socket");
    return -1;
  }

  int opt = 1;
  if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
    perror("Setsockopt failed");
    close(fd);
    return -1;
  }

  int zero_copy = 1;
  if (setsockopt(fd, SOL_SOCKET, SO_ZEROCOPY, &zero_copy, sizeof(zero_copy)) <
      0) {
    perror("Failed to enable TCP_ZEROCOPY");
    return -1;
  }

  struct sockaddr_in server_addr;
  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(port);

  if (bind(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
    perror("Failed to bind socket");
    close(fd);
    return -1;
  }

  if (listen(fd, 1) == -1) {
    perror("Failed to listen on socket");
    close(fd);
    return -1;
  }

  return fd;
}

void set_nonblocking(int fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void fast_socket(int fd) {
  int enable_nodelay = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enable_nodelay,
             sizeof(enable_nodelay));

  int enable_quickack = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_QUICKACK, &enable_quickack,
             sizeof(enable_quickack));

  int buffer_size = 1024;
  setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &buffer_size, sizeof(buffer_size));
}

void reduce_socket_buf(int fd) {
  int buffer_size = 1024;
  setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &buffer_size, sizeof(buffer_size));
}
