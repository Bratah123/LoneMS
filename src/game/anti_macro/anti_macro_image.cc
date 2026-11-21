#include "game/anti_macro/anti_macro_image.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "game/constants/character/anti_macro_constants.h"
#include "util/jpeg.h"
#include "util/rng.h"

namespace lonems::game::anti_macro {

namespace {

using constants::kAntiMacroAlphabet;
using constants::kAntiMacroImageHeight;
using constants::kAntiMacroImageWidth;

constexpr size_t kAntiMacroGlyphColumns = 5;
constexpr size_t kAntiMacroGlyphRows = 7;
constexpr int kAntiMacroGlyphScale = 3;
constexpr int kAntiMacroGlyphWidth =
    static_cast<int>(kAntiMacroGlyphColumns) * kAntiMacroGlyphScale;
constexpr int kAntiMacroGlyphHeight =
    static_cast<int>(kAntiMacroGlyphRows) * kAntiMacroGlyphScale;

using AntiMacroGlyph = std::array<uint8_t, kAntiMacroGlyphRows>;

constexpr std::array<AntiMacroGlyph, 23> kAntiMacroGlyphs = {{
    {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
    {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110},
    {0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110},
    {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111},
    {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000},
    {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
    {0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100},
    {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001},
    {0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001},
    {0b10001, 0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001},
    {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000},
    {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001},
    {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100},
    {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
    {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100},
    {0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b10101, 0b01010},
    {0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001},
    {0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100},
    {0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110},
    {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010},
    {0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110},
    {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000},
    {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100},
}};
static_assert(kAntiMacroGlyphs.size() == kAntiMacroAlphabet.size());

constexpr int kAntiMacroWidth = kAntiMacroImageWidth;
constexpr int kAntiMacroHeight = kAntiMacroImageHeight;
constexpr size_t kAntiMacroChannels = 3;
constexpr size_t kAntiMacroPixelBytes = static_cast<size_t>(kAntiMacroWidth) *
                                        kAntiMacroHeight * kAntiMacroChannels;

constexpr int kAntiMacroSideMargin = 12;
constexpr int kAntiMacroMaxJitterX = 4;
constexpr int kAntiMacroMaxJitterY = 6;
constexpr int kAntiMacroMaxShear = 3;
// _CopyDibToRawCanvas 0x1588F90 skips the last row, so glyphs stay clear
constexpr int kAntiMacroBottomClearRows = 3;

constexpr int kAntiMacroBackgroundLow = 200;
constexpr int kAntiMacroBackgroundHigh = 245;
constexpr int kAntiMacroGlyphColorLow = 0;
constexpr int kAntiMacroGlyphColorHigh = 110;
constexpr int kAntiMacroLineColorLow = 70;
constexpr int kAntiMacroLineColorHigh = 150;
constexpr int kAntiMacroMinLines = 2;
constexpr int kAntiMacroMaxLines = 3;
constexpr int kAntiMacroSpeckleCount = 90;
constexpr int kAntiMacroSpeckleSize = 2;
// _CopyDibToRawCanvas 0x1588F90 keeps 4 bits a channel, so steps reach 16
constexpr int kAntiMacroSpeckleDarkenLow = 24;
constexpr int kAntiMacroSpeckleDarkenHigh = 48;

struct AntiMacroColor {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

class AntiMacroCanvas {
 public:
  void Fill(const AntiMacroColor& left, const AntiMacroColor& right) {
    for (int x = 0; x < kAntiMacroWidth; ++x) {
      const AntiMacroColor color = {.red = Lerp(left.red, right.red, x),
                                    .green = Lerp(left.green, right.green, x),
                                    .blue = Lerp(left.blue, right.blue, x)};
      for (int y = 0; y < kAntiMacroHeight; ++y) {
        Plot(x, y, color);
      }
    }
  }

  void Plot(const int x, const int y, const AntiMacroColor& color) {
    if (x < 0 || y < 0 || x >= kAntiMacroWidth || y >= kAntiMacroHeight) {
      return;
    }
    const size_t offset =
        ((static_cast<size_t>(y) * kAntiMacroWidth) + static_cast<size_t>(x)) *
        kAntiMacroChannels;
    pixels_[offset] = color.red;
    pixels_[offset + 1] = color.green;
    pixels_[offset + 2] = color.blue;
  }

  void Darken(const int x, const int y, const int amount) {
    if (x < 0 || y < 0 || x >= kAntiMacroWidth || y >= kAntiMacroHeight) {
      return;
    }
    const size_t offset =
        ((static_cast<size_t>(y) * kAntiMacroWidth) + static_cast<size_t>(x)) *
        kAntiMacroChannels;
    for (size_t channel = 0; channel < kAntiMacroChannels; ++channel) {
      pixels_[offset + channel] = static_cast<uint8_t>(
          std::max(0, static_cast<int>(pixels_[offset + channel]) - amount));
    }
  }

  [[nodiscard]] const std::array<uint8_t, kAntiMacroPixelBytes>& pixels()
      const {
    return pixels_;
  }

 private:
  static uint8_t Lerp(const uint8_t from, const uint8_t to, const int x) {
    const int span = kAntiMacroWidth - 1;
    return static_cast<uint8_t>(((from * (span - x)) + (to * x)) / span);
  }

  std::array<uint8_t, kAntiMacroPixelBytes> pixels_{};
};

AntiMacroColor RandomAntiMacroColor(util::Rng& random, const int low,
                                    const int high) {
  return {.red = static_cast<uint8_t>(random.NextInt(low, high)),
          .green = static_cast<uint8_t>(random.NextInt(low, high)),
          .blue = static_cast<uint8_t>(random.NextInt(low, high))};
}

void DrawAntiMacroSpeckles(AntiMacroCanvas& canvas, util::Rng& random) {
  for (int i = 0; i < kAntiMacroSpeckleCount; ++i) {
    const int left = random.NextInt(0, kAntiMacroWidth - kAntiMacroSpeckleSize);
    const int top = random.NextInt(0, kAntiMacroHeight - kAntiMacroSpeckleSize);
    const int amount =
        random.NextInt(kAntiMacroSpeckleDarkenLow, kAntiMacroSpeckleDarkenHigh);
    for (int y = 0; y < kAntiMacroSpeckleSize; ++y) {
      for (int x = 0; x < kAntiMacroSpeckleSize; ++x) {
        canvas.Darken(left + x, top + y, amount);
      }
    }
  }
}

void DrawAntiMacroGlyph(AntiMacroCanvas& canvas, const AntiMacroGlyph& glyph,
                        const int left, const int top, const int shear,
                        const AntiMacroColor& color) {
  for (int y = 0; y < kAntiMacroGlyphHeight; ++y) {
    const uint8_t row = glyph[static_cast<size_t>(y / kAntiMacroGlyphScale)];
    const int slant = (shear * ((kAntiMacroGlyphHeight / 2) - y)) /
                      (kAntiMacroGlyphHeight / 2);
    for (int x = 0; x < kAntiMacroGlyphWidth; ++x) {
      const auto column = static_cast<uint32_t>(x / kAntiMacroGlyphScale);
      const uint32_t mask = 1U << (kAntiMacroGlyphColumns - 1 - column);
      if ((row & mask) != 0) {
        canvas.Plot(left + x + slant, top + y, color);
      }
    }
  }
}

void DrawAntiMacroLine(AntiMacroCanvas& canvas, util::Rng& random) {
  const int start_y = random.NextInt(0, kAntiMacroHeight - 1);
  const int end_y = random.NextInt(0, kAntiMacroHeight - 1);
  const AntiMacroColor color = RandomAntiMacroColor(
      random, kAntiMacroLineColorLow, kAntiMacroLineColorHigh);
  const int span = kAntiMacroWidth - 1;
  for (int x = 0; x < kAntiMacroWidth; ++x) {
    const int y = ((start_y * (span - x)) + (end_y * x) + (span / 2)) / span;
    canvas.Plot(x, y, color);
  }
}

}  // namespace

bool RenderQuestion(const std::string_view answer, util::Rng& random,
                    std::vector<uint8_t>& out) {
  out.clear();
  if (answer.size() < constants::kAntiMacroMinAnswerLength ||
      answer.size() > constants::kAntiMacroMaxAnswerLength) {
    return false;
  }
  std::array<size_t, constants::kAntiMacroMaxAnswerLength> glyph_indices{};
  for (size_t i = 0; i < answer.size(); ++i) {
    const size_t index = kAntiMacroAlphabet.find(answer[i]);
    if (index == std::string_view::npos) {
      return false;
    }
    glyph_indices[i] = index;
  }

  AntiMacroCanvas canvas;
  canvas.Fill(RandomAntiMacroColor(random, kAntiMacroBackgroundLow,
                                   kAntiMacroBackgroundHigh),
              RandomAntiMacroColor(random, kAntiMacroBackgroundLow,
                                   kAntiMacroBackgroundHigh));
  DrawAntiMacroSpeckles(canvas, random);

  const int count = static_cast<int>(answer.size());
  const int slot = (kAntiMacroWidth - (2 * kAntiMacroSideMargin)) / count;
  const int jitter_x =
      std::min(kAntiMacroMaxJitterX,
               ((slot - kAntiMacroGlyphWidth) / 2) - kAntiMacroMaxShear);
  const int base_top =
      (kAntiMacroHeight - kAntiMacroBottomClearRows - kAntiMacroGlyphHeight) /
      2;
  const int jitter_y = std::min(kAntiMacroMaxJitterY, base_top);
  for (int i = 0; i < count; ++i) {
    const int left = kAntiMacroSideMargin + (i * slot) +
                     ((slot - kAntiMacroGlyphWidth) / 2) +
                     random.NextInt(-jitter_x, jitter_x);
    const int top = base_top + random.NextInt(-jitter_y, jitter_y);
    const int shear = random.NextInt(-kAntiMacroMaxShear, kAntiMacroMaxShear);
    const AntiMacroColor color = RandomAntiMacroColor(
        random, kAntiMacroGlyphColorLow, kAntiMacroGlyphColorHigh);
    DrawAntiMacroGlyph(canvas,
                       kAntiMacroGlyphs[glyph_indices[static_cast<size_t>(i)]],
                       left, top, shear, color);
  }

  const int lines = random.NextInt(kAntiMacroMinLines, kAntiMacroMaxLines);
  for (int i = 0; i < lines; ++i) {
    DrawAntiMacroLine(canvas, random);
  }

  return util::EncodeJpeg(
      canvas.pixels(), kAntiMacroImageWidth, kAntiMacroImageHeight,
      constants::kAntiMacroJpegQuality, constants::kAntiMacroMaxJpegBytes, out);
}

}  // namespace lonems::game::anti_macro
