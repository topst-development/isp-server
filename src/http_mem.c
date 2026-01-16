#define _GNU_SOURCE

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "main.h"

#include <unistd.h>  // read()
#include <errno.h>   // errno

int handle_mem_access(const char *url, FILE *client_stream) {
  char mode = url[0];
  if (url[1] == '/')
	url += 2;
  else
	url ++;

  unsigned int address = 0;
  unsigned int value = 0;
  unsigned int mask = 0;
  unsigned int count = 0;

  switch (mode) {
  case 'r':
    if (sscanf(url, "%x", &address) != 1)
      return -1;
    break;
  case 'd':
    if (sscanf(url, "%x/%x", &address, &count) != 2)
      return -1;
    break;
  case 'w':
    if (sscanf(url, "%x/%x", &address, &value) != 2)
      return -1;
    break;
  case 'u':
    if (sscanf(url, "%x/%x/%x", &address, &value, &mask) != 3)
      return -1;
    break;
  default:
    return -1;
  }

  if (!(address >= DEFAULT_BASE_ADDR &&
        address <= DEFAULT_BASE_ADDR + MAX_OFFSET && address % 4 == 0))
    return -1;

  uint32_t offset = address - DEFAULT_BASE_ADDR;

  fprintf(client_stream, "HTTP/1.1 200 OK\r\n"
                         "Content-Type: text/plain\r\n"
                         "Access-Control-Allow-Origin: *\r\n");

  switch (mode) {
  case 'r':
    fprintf(client_stream,
            "Content-Length: 8\r\n"
            "Connection: close\r\n\r\n"
            "%08x",
            read_memory(offset));
    break;
  case 'd':
    fprintf(client_stream,
            "Content-Length: %d\r\n"
            "Connection: close\r\n\r\n",
            count * 9);
    dump_memory(offset, count, client_stream);
    break;
  case 'w':
    fprintf(client_stream, "Content-Length: 2\r\n"
                           "Connection: close\r\n\r\n");
    write_memory(offset, value);
    if (offset != 0x0030)
      write_memory(0x0030, 0xffffffff);
    fprintf(client_stream, "ok");
    printf("[%08x]: %08x\n", address, value);
    break;
  case 'u':
    fprintf(client_stream, "Content-Length: 2\r\n"
                           "Connection: close\r\n\r\n");
    update_memory(offset, value, mask);
    fprintf(client_stream, "ok");
    break;
  }

  fflush(client_stream);
  return 0;
}
