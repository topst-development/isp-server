#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>

#define PAGE_SIZE sysconf(_SC_PAGESIZE)
#define MAX_PAGES 16
#define PAGE_MASK (~(PAGE_SIZE -1))

static void *mapped_pages[MAX_PAGES] = {0};
static int mem_fd = -1;

// Initialize memory mapping
int open_memory(uint32_t base_addr, size_t num_pages) {
  if (num_pages > MAX_PAGES) {
    fprintf(stderr, "Error: Number of pages exceeds MAX_PAGES (%d)\n",
            MAX_PAGES);
    return -1;
  }

  mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
  if (mem_fd < 0) {
    perror("open /dev/mem");
    return -1;
  }

  for (size_t i = 0; i < num_pages; i++) {
    void *map = mmap(0, PAGE_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd,
                     base_addr + (i * PAGE_SIZE));
    if (map == MAP_FAILED) {
      perror("mmap");
      close(mem_fd);
      return -1;
    }
    mapped_pages[i] = map;
  }

  return 0;
}

// Read from memory
uint32_t read_memory(uint32_t offset) {
  size_t page_idx = offset / PAGE_SIZE;
  size_t page_offset = offset % PAGE_SIZE;

  if (page_idx >= MAX_PAGES || mapped_pages[page_idx] == NULL) {
    fprintf(stderr, "Error: Invalid offset or unmapped page\n");
    return -1;
  }

  return *(
      (volatile uint32_t *)((uint8_t *)mapped_pages[page_idx] + page_offset));
}

// Write to memory
void write_memory(uint32_t offset, uint32_t value) {
  size_t page_idx = offset / PAGE_SIZE;
  size_t page_offset = offset % PAGE_SIZE;

  if (page_idx >= MAX_PAGES || mapped_pages[page_idx] == NULL) {
    fprintf(stderr, "Error: Invalid offset or unmapped page\n");
    return;
  }

  *((volatile uint32_t *)((uint8_t *)mapped_pages[page_idx] + page_offset)) =
      value;
}

// Update memory with masking
void update_memory(uint32_t offset, uint32_t value, uint32_t mask) {
  size_t page_idx = offset / PAGE_SIZE;
  size_t page_offset = offset % PAGE_SIZE;

  if (page_idx >= MAX_PAGES || mapped_pages[page_idx] == NULL) {
    fprintf(stderr, "Error: Invalid offset or unmapped page\n");
    return;
  }

  volatile uint32_t *addr =
      (volatile uint32_t *)((uint8_t *)mapped_pages[page_idx] + page_offset);

  *addr = (*addr & ~mask) | (value & mask);
}

void dump_memory(uint32_t offset, size_t count, FILE *output) {
  if (!output) {
    fprintf(stderr, "Error: Invalid file pointer\n");
    return;
  }

  const size_t bytes_per_item = 9; // 8 hex digits + '\n'
  const size_t buffer_size = 4095 - (4095 % bytes_per_item);
  char buffer[buffer_size];
  size_t buffer_pos = 0;

  while (count > 0) {
    size_t page_idx = offset / PAGE_SIZE;
    size_t page_offset = offset % PAGE_SIZE;

    if (page_idx >= MAX_PAGES || mapped_pages[page_idx] == NULL) {
      fprintf(stderr, "Error: Invalid offset or unmapped page\n");
      return;
    }

    volatile uint32_t *addr =
        (volatile uint32_t *)((uint8_t *)mapped_pages[page_idx] + page_offset);
    size_t items_in_page = (PAGE_SIZE - page_offset) / sizeof(uint32_t);
    size_t items_to_dump = (count < items_in_page) ? count : items_in_page;

    for (size_t i = 0; i < items_to_dump; i++) {
      snprintf(buffer + buffer_pos, bytes_per_item + 1, "%08x\n", addr[i]);
      buffer_pos += bytes_per_item;

      if (buffer_pos >= buffer_size) {
        fwrite(buffer, 1, buffer_pos, output);
        buffer_pos = 0;
      }
    }

    offset += items_to_dump * sizeof(uint32_t);
    count -= items_to_dump;
  }

  if (buffer_pos > 0) {
    fwrite(buffer, 1, buffer_pos, output);
  }
}

// Cleanup memory mapping
void close_memory() {
  for (size_t i = 0; i < MAX_PAGES; i++) {
    if (mapped_pages[i]) {
      munmap(mapped_pages[i], PAGE_SIZE);
      mapped_pages[i] = NULL;
    }
  }
  if (mem_fd >= 0) {
    close(mem_fd);
    mem_fd = -1;
  }
}

void write_register(uint64_t addr, uint32_t val) {
    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem_fd < 0) {
        perror("open /dev/mem failed");
        return;
    }

    uint64_t page_addr = addr & PAGE_MASK;
    uint64_t page_offset = addr - page_addr;

    void *map_base = mmap(NULL, PAGE_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, page_addr);
    if (map_base == MAP_FAILED) {
        perror("mmap failed");
        close(mem_fd);
        return;
    }

    volatile uint32_t *reg = (volatile uint32_t *)((uint8_t *)map_base + page_offset);
    *reg = val;

    munmap(map_base, PAGE_SIZE);
    close(mem_fd);
}

