#include <arpa/inet.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <zlib.h>

// PNG conversion functions
void generate_png_header(uint8_t *header, int width, int height) {
  uint8_t *ptr = header;

  memcpy(ptr, "\x89PNG\r\n\x1A\n", 8); // PNG signature
  ptr += 8;

  uint32_t ihdr_length = htonl(13);
  memcpy(ptr, &ihdr_length, 4);
  memcpy(ptr + 4, "IHDR", 4);

  uint32_t *ihdr_data = (uint32_t *)(ptr + 8);
  ihdr_data[0] = htonl(width);
  ihdr_data[1] = htonl(height);
  ptr[16] = 8; // Bit Depth
  ptr[17] = 2; // Color Type (RGB)
  ptr[18] = 0; // Compression Method
  ptr[19] = 0; // Filter Method
  ptr[20] = 0; // Interlace Method

  uint32_t crc = crc32(0, (unsigned char *)(ptr + 4), 17);
  *(uint32_t *)(ptr + 21) = htonl(crc);

  ptr += 25;
}

unsigned long generate_png_data(uint8_t *row_data, int width, int height,
                                uint8_t *output) {
  int row_size = width * 3 + 1; // 1-byte filter + RGB data

  unsigned long compressed_size = compressBound(height * row_size);
  if (compress2(output + 4 + 4, &compressed_size, row_data, height * row_size,
                Z_NO_COMPRESSION) != Z_OK) {
    return 0;
  }

  *(uint32_t *)(output) = htonl(compressed_size);
  memcpy(output + 4, "IDAT", 4);

  uint32_t crc = crc32(0, (unsigned char *)(output + 4), compressed_size + 4);
  *(uint32_t *)(output + 4 + 4 + compressed_size) = htonl(crc);

  return compressed_size + 12; // Length + "IDAT" + Data + CRC
}
