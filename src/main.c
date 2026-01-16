#define _GNU_SOURCE

#include <arpa/inet.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

#include "main.h"

void remove_new_dump_block(const char *path);
void send_http_response(int fd, int code, const char *title, const char *body);
void write_register(uint32_t addr, uint32_t val);
void dump_current_registers_to(const char *filepath);

static inline void not_found(FILE *client_stream) {
  if (!client_stream) {
	fprintf(stderr, "not_found: client_stream is NULL!\n");
	return;
  }
  fprintf(client_stream, "HTTP/1.1 404 Not Found\r\n"
                         "Content-Type: text/plain\r\n"
                         "Content-Length: 13\r\n"
                         "Connection: close\r\n\r\n"
                         "404 Not Found");
  fflush(client_stream);
}

int apply_default_dump(FILE *client_stream);

void handle_client_request(int epoll_fd, int client_fd) {
  static char buffer[4096];
  int handle_save_isp_dump(FILE *client_stream, FILE *client_body, int content_length, const char *raw_header, int bytes_read);
  int bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);
  if (bytes_read <= 0) {
    close(client_fd);
    return;
  }

  buffer[bytes_read] = '\0';
  if (strncmp(buffer, "GET ", 4) != 0 && strncmp(buffer, "POST ", 5) != 0) {
    printf(">>> Not GET or POST: %s\n", buffer);
    close(client_fd);
    return;
  }

  char method[8], url[256];
  sscanf(buffer, "%s %s", method, url);

  FILE *client_stream = fdopen(client_fd, "w");
  if (!client_stream) {
    perror("fdopen failed");
    close(client_fd);
    return;
  }

  if (strcmp(url, "/video") == 0) {
    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);

    struct video_ctx *ctx = get_video_context();
    ctx->client_fd = client_fd;
    ctx->client_stream = client_stream;
    handle_video(ctx);
    return;
  } else if (strncmp(url, "/mem/", 5) == 0) {
    if (url[5] != 'd')
      reduce_socket_buf(client_fd);

    if (handle_mem_access(url + 5, client_stream) != 0)
      not_found(client_stream);
  } else if (strncmp(url, "/save_isp_dump", strlen("/save_isp_dump")) == 0) {
    FILE *client_body = fdopen(client_fd, "r");
		if (!client_body) {
			perror("fdopen failed for body");
	        not_found(client_stream);
	    } else {
	        char *content_length_str = strstr(buffer, "Content-Length: ");
	        int content_length = 0;
	        if (content_length_str) {
	            sscanf(content_length_str, "Content-Length: %d", &content_length);
	        }

				
	        handle_save_isp_dump(client_stream, client_body, content_length, buffer, bytes_read);
	        fclose(client_body);
	    }
	    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);
	    close(client_fd);
	    return;
	} else if (strncmp(url, "/reset_isp_defaults", strlen("/reset_isp_defaults")) == 0) {
		apply_default_dump(client_stream);
		epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);
		close(client_fd);
		return;
	}
	else {
	    not_found(client_stream);
	}	

  epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, NULL);
  fclose(client_stream);
  close(client_fd);
}

int apply_default_dump(FILE *client_stream)
{
    if (!client_stream) {
        fprintf(stderr, "client_stream is NULL\n");
        return -1;
    }
	remove_new_dump_block("/lib/firmware/topst_isp_fw_d3_ov5647.btset");

    const char *dump_path = "/lib/firmware/isp_default_d3_ov5647.dump";
    FILE *fp = fopen(dump_path, "r");
    if (!fp) {
        perror("Opening default dump failed");
        not_found(client_stream);
        return -1;
    }

    uint32_t addr, val;
    int count = 0;
    while (fscanf(fp, "%x %x", &addr, &val) == 2) {
	    if (addr < 0x1BC80000 || addr > 0x1BC8FFFF) {
	        fprintf(stderr, "ERROR: suspicious address: 0x%08x\n", addr);
	        continue;
	    }

        write_register(addr, val);
        count++;
    }
    printf(">>> Finished writing %d registers\n", count);
    fclose(fp);

    fprintf(client_stream,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: 2\r\n"
        "Connection: close\r\n\r\n"
        "OK");
    fflush(client_stream);

    return 0;
}

int main() {
  if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
    perror("signal");
    return 1;
  }

  if (init_video() != 0) {
    return -1;
  }

  if (open_memory(DEFAULT_BASE_ADDR, 16) != 0) {
    stop_video();
    return -1;
  }

  int server_fd = open_server(HTTP_PORT);
  if (server_fd == -1) {
    return -1;
  }

  set_nonblocking(server_fd);

  int epoll_fd = epoll_create1(0);
  if (epoll_fd == -1) {
    perror("epoll_create1");
    close(server_fd);
    return 1;
  }

  struct epoll_event event = {.events = EPOLLIN, .data.fd = server_fd};
  epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event);

  struct epoll_event events[MAX_EVENTS];
  printf("Server is running on port %d\n", HTTP_PORT);

  while (1) {
    int n_events = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
    for (int i = 0; i < n_events; i++) {
      if (events[i].data.fd == server_fd) {
        int client_fd = accept(server_fd, NULL, NULL);
        if (client_fd == -1) {
          perror("accept");
          continue;
        }

        fast_socket(client_fd);

        struct epoll_event client_event = {.events = EPOLLIN,
                                           .data.fd = client_fd};
        epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &client_event);
        continue;
      }

      handle_client_request(epoll_fd, events[i].data.fd);
    }
  }

  close(server_fd);
  close(epoll_fd);

  stop_video();
  close_memory();

  return 0;
}
