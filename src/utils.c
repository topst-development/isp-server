#include <stdint.h>

#include "main.h"

#include <arm_neon.h>

// ARGB to RGB row data conversion
void convert_argb_to_rgb(const uint8_t *argb, uint8_t *row_data, int width,
                         int height) {
  int row_size = width * 3 + 1; // 1-byte filter + RGB data
  uint8_t *row_ptr = row_data;

  int i = 0;
  int num_pixels = width * height;

  for (int y = 0; y < height; y++) {
    *row_ptr++ = 0; // no filter

    for (i = 0; i <= width - 8; i += 8) {
      uint8x8x4_t argb_data = vld4_u8(&argb[(y * width + i) * 4]);
      uint8x8x3_t rgb_data = {
          argb_data.val[2], // R
          argb_data.val[1], // G
          argb_data.val[0]  // B
      };
      vst3_u8(&row_ptr[i * 3], rgb_data);
    }

    for (; i < width; i++) {
      int idx = (y * width + i) * 4;
      row_ptr[i * 3 + 0] = argb[idx + 2]; // R
      row_ptr[i * 3 + 1] = argb[idx + 1]; // G
      row_ptr[i * 3 + 2] = argb[idx + 0]; // B
    }

    row_ptr += width * 3;
  }
}
