#include "wz/skill_formula.h"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>

namespace lonems::wz {

namespace {

class FormulaParser {
 public:
  FormulaParser(const std::string_view text, const int32_t x)
      : text_(text), x_(x) {}

  std::optional<double> Parse() {
    std::optional<double> value = Expression();
    SkipNoise();
    if (!value || position_ != text_.size()) {
      return std::nullopt;
    }
    return value;
  }

 private:
  // The dump keeps escaped line breaks ("\r\n" as text) and stray spaces.
  void SkipNoise() {
    while (position_ < text_.size()) {
      const char c = text_[position_];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        ++position_;
      } else if (c == '\\' && position_ + 1 < text_.size() &&
                 (text_[position_ + 1] == 'r' || text_[position_ + 1] == 'n')) {
        position_ += 2;
      } else {
        return;
      }
    }
  }

  bool Consume(const char expected) {
    SkipNoise();
    if (position_ < text_.size() && text_[position_] == expected) {
      ++position_;
      return true;
    }
    return false;
  }

  std::optional<double> Expression() {
    std::optional<double> value = Term();
    while (value) {
      if (Consume('+')) {
        const std::optional<double> right = Term();
        value = right ? std::optional(*value + *right) : std::nullopt;
      } else if (Consume('-')) {
        const std::optional<double> right = Term();
        value = right ? std::optional(*value - *right) : std::nullopt;
      } else {
        break;
      }
    }
    return value;
  }

  std::optional<double> Term() {
    std::optional<double> value = Unary();
    while (value) {
      if (Consume('*')) {
        const std::optional<double> right = Unary();
        value = right ? std::optional(*value * *right) : std::nullopt;
      } else if (Consume('/')) {
        const std::optional<double> right = Unary();
        value = right && *right != 0 ? std::optional(*value / *right)
                                     : std::nullopt;
      } else {
        break;
      }
    }
    return value;
  }

  std::optional<double> Unary() {
    if (Consume('-')) {
      const std::optional<double> value = Unary();
      return value ? std::optional(-*value) : std::nullopt;
    }
    if (Consume('+')) {
      return Unary();
    }
    return Primary();
  }

  std::optional<double> Primary() {
    SkipNoise();
    if (position_ >= text_.size()) {
      return std::nullopt;
    }
    const char c = text_[position_];
    if (c == '(') {
      ++position_;
      const std::optional<double> value = Expression();
      return value && Consume(')') ? value : std::nullopt;
    }
    if (c == 'x' || c == 'X' || c == 'y') {
      ++position_;
      return static_cast<double>(x_);
    }
    if ((c == 'u' || c == 'd') && position_ + 1 < text_.size() &&
        text_[position_ + 1] == '(') {
      position_ += 2;
      const std::optional<double> value = Expression();
      if (!value || !Consume(')')) {
        return std::nullopt;
      }
      return c == 'u' ? std::ceil(*value) : std::floor(*value);
    }
    if ((c >= '0' && c <= '9') || c == '.') {
      double number = 0;
      const auto [end, error] = std::from_chars(
          text_.data() + position_, text_.data() + text_.size(), number);
      if (error != std::errc{}) {
        return std::nullopt;
      }
      position_ = static_cast<size_t>(end - text_.data());
      return number;
    }
    return std::nullopt;
  }

  std::string_view text_;
  int32_t x_;
  size_t position_ = 0;
};

}  // namespace

std::optional<double> EvaluateSkillFormula(const std::string_view formula,
                                           const int32_t x) {
  return FormulaParser(formula, x).Parse();
}

}  // namespace lonems::wz
