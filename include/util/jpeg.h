#ifndef LONEMS_UTIL_JPEG_H_
#define LONEMS_UTIL_JPEG_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace lonems::util {

// Baseline JFIF, three components 4:4:4. False when out would pass max_bytes
[[nodiscard]] bool EncodeJpeg(std::span<const uint8_t> rgb, uint16_t width,
                              uint16_t height, int quality, size_t max_bytes,
                              std::vector<uint8_t>& out);

}  // namespace lonems::util

#endif  // LONEMS_UTIL_JPEG_H_
