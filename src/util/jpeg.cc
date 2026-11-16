#include "util/jpeg.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace lonems::util {

namespace {

constexpr size_t kJpegBlockSize = 8;
constexpr size_t kJpegBlockArea = kJpegBlockSize * kJpegBlockSize;
constexpr size_t kJpegComponentCount = 3;
constexpr size_t kJpegHuffmanCodeCount = 16;
constexpr size_t kJpegMaxSymbols = 256;

constexpr uint8_t kJpegMarkerPrefix = 0xFF;
constexpr uint8_t kJpegSoi = 0xD8;
constexpr uint8_t kJpegEoi = 0xD9;
constexpr uint8_t kJpegApp0 = 0xE0;
constexpr uint8_t kJpegDqt = 0xDB;
constexpr uint8_t kJpegSof0 = 0xC0;
constexpr uint8_t kJpegDht = 0xC4;
constexpr uint8_t kJpegSos = 0xDA;
constexpr uint8_t kJpegStuffedZero = 0x00;
constexpr uint32_t kJpegBitsPerByte = 8;
constexpr uint32_t kJpegFillBits = 0x7F;

constexpr uint16_t kJpegApp0Length = 16;
constexpr std::array<uint8_t, 5> kJpegJfifIdentifier = {'J', 'F', 'I', 'F', 0};
constexpr uint8_t kJpegJfifMajorVersion = 1;
constexpr uint8_t kJpegJfifMinorVersion = 1;
constexpr uint8_t kJpegJfifDensityUnitsAspect = 0;
constexpr uint16_t kJpegJfifDensity = 1;
constexpr uint8_t kJpegJfifThumbnailSize = 0;
constexpr uint8_t kJpegSamplePrecision = 8;
constexpr uint8_t kJpegSampling1x1 = 0x11;
constexpr uint8_t kJpegSpectralStart = 0;
constexpr uint8_t kJpegSpectralEnd = 63;
constexpr uint8_t kJpegSuccessiveApproximation = 0;

constexpr uint8_t kJpegLuminanceTable = 0;
constexpr uint8_t kJpegChrominanceTable = 1;
constexpr uint8_t kJpegDcClass = 0x00;
constexpr uint8_t kJpegAcClass = 0x10;
constexpr uint8_t kJpegEndOfBlock = 0x00;
constexpr uint8_t kJpegZeroRun16 = 0xF0;
constexpr int kJpegMaxZeroRun = 16;
constexpr int kJpegMaxCoefficient = 1023;

constexpr int kJpegMinQuality = 1;
constexpr int kJpegMaxQuality = 100;
constexpr int kJpegQualityPivot = 50;
constexpr int kJpegPercent = 100;
constexpr int kJpegLowQualityScale = 5000;
constexpr int kJpegHighQualityScale = 200;
constexpr int kJpegMinQuant = 1;
constexpr int kJpegMaxQuant = 255;

constexpr float kJpegLevelShift = 128.0F;
constexpr float kJpegChromaOffset = 128.0F;

constexpr std::array<uint8_t, kJpegBlockArea> kJpegZigzag = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

constexpr std::array<uint8_t, kJpegBlockArea> kJpegLuminanceQuant = {
    16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,
    14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
    18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};

constexpr std::array<uint8_t, kJpegBlockArea> kJpegChrominanceQuant = {
    17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99};

constexpr std::array<uint8_t, kJpegHuffmanCodeCount> kJpegDcLuminanceBits = {
    0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0};
constexpr std::array<uint8_t, 12> kJpegDcLuminanceValues = {0, 1, 2, 3, 4,  5,
                                                            6, 7, 8, 9, 10, 11};

constexpr std::array<uint8_t, kJpegHuffmanCodeCount> kJpegDcChrominanceBits = {
    0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0};
constexpr std::array<uint8_t, 12> kJpegDcChrominanceValues = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

constexpr std::array<uint8_t, kJpegHuffmanCodeCount> kJpegAcLuminanceBits = {
    0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D};
constexpr std::array<uint8_t, 162> kJpegAcLuminanceValues = {
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06,
    0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08,
    0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72,
    0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45,
    0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
    0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75,
    0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3,
    0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
    0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9,
    0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4,
    0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA};

constexpr std::array<uint8_t, kJpegHuffmanCodeCount> kJpegAcChrominanceBits = {
    0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77};
constexpr std::array<uint8_t, 162> kJpegAcChrominanceValues = {
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41,
    0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
    0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1,
    0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
    0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44,
    0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
    0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74,
    0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A,
    0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4,
    0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
    0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
    0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4,
    0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA};

constexpr size_t JpegSymbolCount(
    const std::array<uint8_t, kJpegHuffmanCodeCount>& bits) {
  size_t count = 0;
  for (const uint8_t length_count : bits) {
    count += length_count;
  }
  return count;
}

static_assert(JpegSymbolCount(kJpegDcLuminanceBits) ==
              kJpegDcLuminanceValues.size());
static_assert(JpegSymbolCount(kJpegDcChrominanceBits) ==
              kJpegDcChrominanceValues.size());
static_assert(JpegSymbolCount(kJpegAcLuminanceBits) ==
              kJpegAcLuminanceValues.size());
static_assert(JpegSymbolCount(kJpegAcChrominanceBits) ==
              kJpegAcChrominanceValues.size());

constexpr float kJpegRgbToYRed = 0.299F;
constexpr float kJpegRgbToYGreen = 0.587F;
constexpr float kJpegRgbToYBlue = 0.114F;
constexpr float kJpegRgbToCbRed = -0.168736F;
constexpr float kJpegRgbToCbGreen = -0.331264F;
constexpr float kJpegRgbToCbBlue = 0.5F;
constexpr float kJpegRgbToCrRed = 0.5F;
constexpr float kJpegRgbToCrGreen = -0.418688F;
constexpr float kJpegRgbToCrBlue = -0.081312F;

constexpr float kJpegAanCos4 = 0.707106781F;
constexpr float kJpegAanRotate = 0.382683433F;
constexpr float kJpegAanEvenScale = 0.541196100F;
constexpr float kJpegAanOddScale = 1.306562965F;
constexpr float kJpegAanOutputScale = 8.0F;
constexpr std::array<float, kJpegBlockSize> kJpegAanScale = {
    1.0F, 1.387039845F, 1.306562965F, 1.175875602F,
    1.0F, 0.785694958F, 0.541196100F, 0.275899379F};

struct JpegHuffmanCodes {
  std::array<uint16_t, kJpegMaxSymbols> code{};
  std::array<uint8_t, kJpegMaxSymbols> length{};
};

JpegHuffmanCodes BuildJpegHuffmanCodes(
    const std::array<uint8_t, kJpegHuffmanCodeCount>& bits,
    const std::span<const uint8_t> values) {
  JpegHuffmanCodes codes;
  uint16_t code = 0;
  size_t symbol = 0;
  for (size_t length = 0; length < kJpegHuffmanCodeCount; ++length) {
    for (uint8_t i = 0; i < bits[length]; ++i) {
      const uint8_t value = values[symbol++];
      codes.code[value] = code++;
      codes.length[value] = static_cast<uint8_t>(length + 1);
    }
    code = static_cast<uint16_t>(code << 1U);
  }
  return codes;
}

using JpegQuantTable = std::array<uint8_t, kJpegBlockArea>;
using JpegBlock = std::array<float, kJpegBlockArea>;

JpegQuantTable ScaleJpegQuantTable(const JpegQuantTable& base,
                                   const int quality) {
  const int scale = quality < kJpegQualityPivot
                        ? kJpegLowQualityScale / quality
                        : kJpegHighQualityScale - (2 * quality);
  JpegQuantTable scaled{};
  for (size_t i = 0; i < kJpegBlockArea; ++i) {
    const int value = ((base[i] * scale) + (kJpegPercent / 2)) / kJpegPercent;
    scaled[i] =
        static_cast<uint8_t>(std::clamp(value, kJpegMinQuant, kJpegMaxQuant));
  }
  return scaled;
}

JpegBlock JpegQuantReciprocals(const JpegQuantTable& table) {
  JpegBlock reciprocals{};
  for (size_t row = 0; row < kJpegBlockSize; ++row) {
    for (size_t col = 0; col < kJpegBlockSize; ++col) {
      const size_t index = (row * kJpegBlockSize) + col;
      reciprocals[index] =
          1.0F / (static_cast<float>(table[index]) * kJpegAanScale[row] *
                  kJpegAanScale[col] * kJpegAanOutputScale);
    }
  }
  return reciprocals;
}

void JpegForwardDct8(float* const data, const size_t stride) {
  const float tmp0 = data[0] + data[7 * stride];
  const float tmp7 = data[0] - data[7 * stride];
  const float tmp1 = data[stride] + data[6 * stride];
  const float tmp6 = data[stride] - data[6 * stride];
  const float tmp2 = data[2 * stride] + data[5 * stride];
  const float tmp5 = data[2 * stride] - data[5 * stride];
  const float tmp3 = data[3 * stride] + data[4 * stride];
  const float tmp4 = data[3 * stride] - data[4 * stride];

  const float even10 = tmp0 + tmp3;
  const float even13 = tmp0 - tmp3;
  const float even11 = tmp1 + tmp2;
  const float even12 = tmp1 - tmp2;
  data[0] = even10 + even11;
  data[4 * stride] = even10 - even11;
  const float z1 = (even12 + even13) * kJpegAanCos4;
  data[2 * stride] = even13 + z1;
  data[6 * stride] = even13 - z1;

  const float odd10 = tmp4 + tmp5;
  const float odd11 = tmp5 + tmp6;
  const float odd12 = tmp6 + tmp7;
  const float z5 = (odd10 - odd12) * kJpegAanRotate;
  const float z2 = (kJpegAanEvenScale * odd10) + z5;
  const float z4 = (kJpegAanOddScale * odd12) + z5;
  const float z3 = odd11 * kJpegAanCos4;
  const float z11 = tmp7 + z3;
  const float z13 = tmp7 - z3;
  data[5 * stride] = z13 + z2;
  data[3 * stride] = z13 - z2;
  data[stride] = z11 + z4;
  data[7 * stride] = z11 - z4;
}

// Arai-Agui-Nakajima, so the output carries kJpegAanScale per row and column
void JpegForwardDct(JpegBlock& block) {
  for (size_t row = 0; row < kJpegBlockSize; ++row) {
    JpegForwardDct8(&block[row * kJpegBlockSize], 1);
  }
  for (size_t col = 0; col < kJpegBlockSize; ++col) {
    JpegForwardDct8(&block[col], kJpegBlockSize);
  }
}

class JpegBitWriter {
 public:
  JpegBitWriter(std::vector<uint8_t>& out, const size_t max_bytes)
      : out_(out), max_bytes_(max_bytes) {}

  void WriteByte(const uint8_t value) {
    if (out_.size() >= max_bytes_) {
      overflow_ = true;
      return;
    }
    out_.push_back(value);
  }

  void WriteWord(const uint16_t value) {
    WriteByte(static_cast<uint8_t>(value >> 8U));
    WriteByte(static_cast<uint8_t>(value & 0xFFU));
  }

  void WriteMarker(const uint8_t marker) {
    WriteByte(kJpegMarkerPrefix);
    WriteByte(marker);
  }

  void WriteBits(const uint32_t bits, const uint32_t count) {
    accumulator_ = (accumulator_ << count) | (bits & ((1U << count) - 1U));
    pending_ += count;
    while (pending_ >= kJpegBitsPerByte) {
      pending_ -= kJpegBitsPerByte;
      WriteEntropyByte(static_cast<uint8_t>(accumulator_ >> pending_));
    }
    accumulator_ &= (1U << pending_) - 1U;
  }

  // Pad the last entropy byte with 1 bits
  void FlushBits() {
    if (pending_ != 0) {
      WriteBits(kJpegFillBits, kJpegBitsPerByte - pending_);
    }
  }

  [[nodiscard]] bool overflow() const { return overflow_; }

 private:
  // A 0xFF in entropy data is followed by a stuffed 0x00
  void WriteEntropyByte(const uint8_t value) {
    WriteByte(value);
    if (value == kJpegMarkerPrefix) {
      WriteByte(kJpegStuffedZero);
    }
  }

  std::vector<uint8_t>& out_;
  size_t max_bytes_;
  uint32_t accumulator_ = 0;
  uint32_t pending_ = 0;
  bool overflow_ = false;
};

uint32_t JpegMagnitudeCategory(const int value) {
  auto magnitude = static_cast<uint32_t>(value < 0 ? -value : value);
  uint32_t category = 0;
  while (magnitude != 0) {
    magnitude >>= 1U;
    ++category;
  }
  return category;
}

void WriteJpegMagnitude(JpegBitWriter& writer, const int value,
                        const uint32_t category) {
  const int bits = value < 0 ? value - 1 : value;
  writer.WriteBits(static_cast<uint32_t>(bits) & ((1U << category) - 1U),
                   category);
}

void WriteJpegSymbol(JpegBitWriter& writer, const JpegHuffmanCodes& codes,
                     const uint8_t symbol) {
  writer.WriteBits(codes.code[symbol], codes.length[symbol]);
}

struct JpegComponentState {
  const JpegBlock* reciprocals;
  const JpegHuffmanCodes* dc;
  const JpegHuffmanCodes* ac;
  int previous_dc = 0;
};

int QuantizeJpegCoefficient(const float value, const float reciprocal) {
  const float scaled = value * reciprocal;
  const auto rounded =
      static_cast<int>(scaled < 0.0F ? scaled - 0.5F : scaled + 0.5F);
  return std::clamp(rounded, -kJpegMaxCoefficient, kJpegMaxCoefficient);
}

void EncodeJpegBlock(JpegBitWriter& writer, JpegBlock& block,
                     JpegComponentState& state) {
  JpegForwardDct(block);
  std::array<int, kJpegBlockArea> zigzag{};
  for (size_t k = 0; k < kJpegBlockArea; ++k) {
    const size_t natural = kJpegZigzag[k];
    zigzag[k] =
        QuantizeJpegCoefficient(block[natural], (*state.reciprocals)[natural]);
  }

  const int dc_diff = zigzag[0] - state.previous_dc;
  state.previous_dc = zigzag[0];
  const uint32_t dc_category = JpegMagnitudeCategory(dc_diff);
  WriteJpegSymbol(writer, *state.dc, static_cast<uint8_t>(dc_category));
  WriteJpegMagnitude(writer, dc_diff, dc_category);

  int zero_run = 0;
  for (size_t k = 1; k < kJpegBlockArea; ++k) {
    if (zigzag[k] == 0) {
      ++zero_run;
      continue;
    }
    while (zero_run >= kJpegMaxZeroRun) {
      WriteJpegSymbol(writer, *state.ac, kJpegZeroRun16);
      zero_run -= kJpegMaxZeroRun;
    }
    const uint32_t category = JpegMagnitudeCategory(zigzag[k]);
    WriteJpegSymbol(writer, *state.ac,
                    static_cast<uint8_t>(
                        (static_cast<uint32_t>(zero_run) << 4U) | category));
    WriteJpegMagnitude(writer, zigzag[k], category);
    zero_run = 0;
  }
  if (zero_run > 0) {
    WriteJpegSymbol(writer, *state.ac, kJpegEndOfBlock);
  }
}

void WriteJpegHeaders(JpegBitWriter& writer, const JpegQuantTable& luminance,
                      const JpegQuantTable& chrominance, const uint16_t width,
                      const uint16_t height) {
  writer.WriteMarker(kJpegSoi);

  writer.WriteMarker(kJpegApp0);
  writer.WriteWord(kJpegApp0Length);
  for (const uint8_t byte : kJpegJfifIdentifier) {
    writer.WriteByte(byte);
  }
  writer.WriteByte(kJpegJfifMajorVersion);
  writer.WriteByte(kJpegJfifMinorVersion);
  writer.WriteByte(kJpegJfifDensityUnitsAspect);
  writer.WriteWord(kJpegJfifDensity);
  writer.WriteWord(kJpegJfifDensity);
  writer.WriteByte(kJpegJfifThumbnailSize);
  writer.WriteByte(kJpegJfifThumbnailSize);

  writer.WriteMarker(kJpegDqt);
  writer.WriteWord(static_cast<uint16_t>(2 + (2 * (1 + kJpegBlockArea))));
  const std::array<const JpegQuantTable*, 2> tables = {&luminance,
                                                       &chrominance};
  for (size_t id = 0; id < tables.size(); ++id) {
    writer.WriteByte(static_cast<uint8_t>(id));
    for (const uint8_t natural : kJpegZigzag) {
      writer.WriteByte((*tables[id])[natural]);
    }
  }

  writer.WriteMarker(kJpegSof0);
  writer.WriteWord(static_cast<uint16_t>(8 + (3 * kJpegComponentCount)));
  writer.WriteByte(kJpegSamplePrecision);
  writer.WriteWord(height);
  writer.WriteWord(width);
  writer.WriteByte(static_cast<uint8_t>(kJpegComponentCount));
  for (uint8_t component = 0; component < kJpegComponentCount; ++component) {
    writer.WriteByte(static_cast<uint8_t>(component + 1));
    writer.WriteByte(kJpegSampling1x1);
    writer.WriteByte(component == 0 ? kJpegLuminanceTable
                                    : kJpegChrominanceTable);
  }

  struct HuffmanSpec {
    uint8_t table_class_id;
    const std::array<uint8_t, kJpegHuffmanCodeCount>* bits;
    std::span<const uint8_t> values;
  };
  const std::array<HuffmanSpec, 4> specs = {{
      {.table_class_id = kJpegDcClass | kJpegLuminanceTable,
       .bits = &kJpegDcLuminanceBits,
       .values = kJpegDcLuminanceValues},
      {.table_class_id = kJpegAcClass | kJpegLuminanceTable,
       .bits = &kJpegAcLuminanceBits,
       .values = kJpegAcLuminanceValues},
      {.table_class_id = kJpegDcClass | kJpegChrominanceTable,
       .bits = &kJpegDcChrominanceBits,
       .values = kJpegDcChrominanceValues},
      {.table_class_id = kJpegAcClass | kJpegChrominanceTable,
       .bits = &kJpegAcChrominanceBits,
       .values = kJpegAcChrominanceValues},
  }};
  size_t dht_length = 2;
  for (const HuffmanSpec& spec : specs) {
    dht_length += 1 + kJpegHuffmanCodeCount + spec.values.size();
  }
  writer.WriteMarker(kJpegDht);
  writer.WriteWord(static_cast<uint16_t>(dht_length));
  for (const HuffmanSpec& spec : specs) {
    writer.WriteByte(spec.table_class_id);
    for (const uint8_t count : *spec.bits) {
      writer.WriteByte(count);
    }
    for (const uint8_t value : spec.values) {
      writer.WriteByte(value);
    }
  }

  writer.WriteMarker(kJpegSos);
  writer.WriteWord(static_cast<uint16_t>(6 + (2 * kJpegComponentCount)));
  writer.WriteByte(static_cast<uint8_t>(kJpegComponentCount));
  for (uint8_t component = 0; component < kJpegComponentCount; ++component) {
    const uint8_t table =
        component == 0 ? kJpegLuminanceTable : kJpegChrominanceTable;
    writer.WriteByte(static_cast<uint8_t>(component + 1));
    writer.WriteByte(static_cast<uint8_t>((table << 4U) | table));
  }
  writer.WriteByte(kJpegSpectralStart);
  writer.WriteByte(kJpegSpectralEnd);
  writer.WriteByte(kJpegSuccessiveApproximation);
}

void LoadJpegMcu(const std::span<const uint8_t> rgb, const size_t width,
                 const size_t height, const size_t left, const size_t top,
                 std::array<JpegBlock, kJpegComponentCount>& blocks) {
  for (size_t y = 0; y < kJpegBlockSize; ++y) {
    const size_t source_y = std::min(top + y, height - 1);
    for (size_t x = 0; x < kJpegBlockSize; ++x) {
      const size_t source_x = std::min(left + x, width - 1);
      const size_t offset = ((source_y * width) + source_x) * 3;
      const auto red = static_cast<float>(rgb[offset]);
      const auto green = static_cast<float>(rgb[offset + 1]);
      const auto blue = static_cast<float>(rgb[offset + 2]);
      const size_t index = (y * kJpegBlockSize) + x;
      blocks[0][index] = (kJpegRgbToYRed * red) + (kJpegRgbToYGreen * green) +
                         (kJpegRgbToYBlue * blue) - kJpegLevelShift;
      blocks[1][index] = (kJpegRgbToCbRed * red) + (kJpegRgbToCbGreen * green) +
                         (kJpegRgbToCbBlue * blue) + kJpegChromaOffset -
                         kJpegLevelShift;
      blocks[2][index] = (kJpegRgbToCrRed * red) + (kJpegRgbToCrGreen * green) +
                         (kJpegRgbToCrBlue * blue) + kJpegChromaOffset -
                         kJpegLevelShift;
    }
  }
}

}  // namespace

bool EncodeJpeg(const std::span<const uint8_t> rgb, const uint16_t width,
                const uint16_t height, const int quality,
                const size_t max_bytes, std::vector<uint8_t>& out) {
  out.clear();
  const size_t pixel_width = width;
  const size_t pixel_height = height;
  if (pixel_width == 0 || pixel_height == 0 ||
      rgb.size() != pixel_width * pixel_height * kJpegComponentCount) {
    return false;
  }

  const int clamped_quality =
      std::clamp(quality, kJpegMinQuality, kJpegMaxQuality);
  const JpegQuantTable luminance =
      ScaleJpegQuantTable(kJpegLuminanceQuant, clamped_quality);
  const JpegQuantTable chrominance =
      ScaleJpegQuantTable(kJpegChrominanceQuant, clamped_quality);
  const JpegBlock luminance_reciprocals = JpegQuantReciprocals(luminance);
  const JpegBlock chrominance_reciprocals = JpegQuantReciprocals(chrominance);
  const JpegHuffmanCodes dc_luminance =
      BuildJpegHuffmanCodes(kJpegDcLuminanceBits, kJpegDcLuminanceValues);
  const JpegHuffmanCodes ac_luminance =
      BuildJpegHuffmanCodes(kJpegAcLuminanceBits, kJpegAcLuminanceValues);
  const JpegHuffmanCodes dc_chrominance =
      BuildJpegHuffmanCodes(kJpegDcChrominanceBits, kJpegDcChrominanceValues);
  const JpegHuffmanCodes ac_chrominance =
      BuildJpegHuffmanCodes(kJpegAcChrominanceBits, kJpegAcChrominanceValues);

  std::array<JpegComponentState, kJpegComponentCount> states = {{
      {.reciprocals = &luminance_reciprocals,
       .dc = &dc_luminance,
       .ac = &ac_luminance},
      {.reciprocals = &chrominance_reciprocals,
       .dc = &dc_chrominance,
       .ac = &ac_chrominance},
      {.reciprocals = &chrominance_reciprocals,
       .dc = &dc_chrominance,
       .ac = &ac_chrominance},
  }};

  out.reserve(std::min(max_bytes, rgb.size()));
  JpegBitWriter writer(out, max_bytes);
  WriteJpegHeaders(writer, luminance, chrominance, width, height);

  std::array<JpegBlock, kJpegComponentCount> blocks{};
  for (size_t top = 0; top < pixel_height && !writer.overflow();
       top += kJpegBlockSize) {
    for (size_t left = 0; left < pixel_width && !writer.overflow();
         left += kJpegBlockSize) {
      LoadJpegMcu(rgb, pixel_width, pixel_height, left, top, blocks);
      for (size_t component = 0; component < kJpegComponentCount; ++component) {
        EncodeJpegBlock(writer, blocks[component], states[component]);
      }
    }
  }
  writer.FlushBits();
  writer.WriteMarker(kJpegEoi);

  if (writer.overflow()) {
    out.clear();
    return false;
  }
  return true;
}

}  // namespace lonems::util
