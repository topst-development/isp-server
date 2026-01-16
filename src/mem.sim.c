#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int open_memory(uint32_t base_addr, size_t num_pages) {
  return srand(time(NULL)), 0;
}

uint32_t read_memory(uint32_t offset) { return (uint32_t)rand(); }

void write_memory(uint32_t offset, uint32_t value) {}

void update_memory(uint32_t offset, uint32_t value, uint32_t mask) {}

void dump_memory(uint32_t offset, size_t count, FILE *output) {
  for (size_t i = 0; i < count; i++) {
    uint32_t random_value = (uint32_t)rand();
    fprintf(output, "%08x\n", random_value);
  }
}

void close_memory() {}
