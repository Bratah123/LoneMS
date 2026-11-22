#ifndef LONEMS_UTIL_TOML_READER_H_
#define LONEMS_UTIL_TOML_READER_H_

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "util/load_error.h"

namespace lonems::util {

[[nodiscard]] inline std::string JoinKeys(
    const std::span<const std::string_view> keys) {
  std::string joined;
  for (const std::string_view key : keys) {
    joined += joined.empty() ? "" : ", ";
    joined += key;
  }
  return joined;
}

// The regular .toml files of directory in name order, so errors repeat
[[nodiscard]] std::vector<std::filesystem::path> TomlFilesIn(
    const std::filesystem::path& directory);

// override_variable when set, else the data folder joined with relative
[[nodiscard]] std::filesystem::path DataPathFromEnvironment(
    const char* override_variable, std::string_view relative);

template <typename ErrorType = LoadError>
class TomlReader {
 public:
  TomlReader(std::string path, std::vector<ErrorType>& errors)
      : path_(std::move(path)), errors_(errors) {}
  TomlReader(std::string path, std::vector<ErrorType>& errors,
             std::vector<std::string>& warnings)
      : path_(std::move(path)), errors_(errors), warnings_(&warnings) {}

  void Error(const int32_t line, const std::string_view key,
             const std::string_view message) {
    errors_.push_back({.path = path_,
                       .line = line,
                       .key = std::string(key),
                       .message = std::string(message)});
  }
  void Error(const toml::source_region& source, const std::string_view key,
             const std::string_view message) {
    Error(static_cast<int32_t>(source.begin.line), key, message);
  }
  void Error(const toml::node& node, const std::string_view key,
             const std::string_view message) {
    Error(node.source(), key, message);
  }

  // Dropped unless the reader was constructed with warnings
  void Warn(const int32_t line, const std::string_view message) {
    if (warnings_ != nullptr) {
      warnings_->push_back(std::format("{}:{}: {}", path_, line, message));
    }
  }

  [[nodiscard]] size_t error_count() const { return errors_.size(); }
  [[nodiscard]] const std::string& path() const { return path_; }

  // Every key must be one of allowed
  void CheckKeys(const toml::table& table,
                 const std::span<const std::string_view> allowed,
                 const std::string_view where) {
    for (auto&& [key, node] : table) {
      if (!std::ranges::contains(allowed, key.str())) {
        Error(node, key.str(),
              std::format("unknown key in {} (valid: {})", where,
                          JoinKeys(allowed)));
      }
    }
  }

  // Table is a toml::table or any view with get(key)
  template <typename T = int64_t, typename Table>
  std::optional<T> Int(const Table& table, const std::string_view key,
                       const int64_t min, const int64_t max) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<int64_t> value = node->value_exact<int64_t>();
    if (!value) {
      Error(*node, key, "must be an integer");
      return std::nullopt;
    }
    if (*value < min || *value > max) {
      Error(*node, key,
            std::format("{} is out of range {}..{}", *value, min, max));
      return std::nullopt;
    }
    return static_cast<T>(*value);
  }

  std::optional<int64_t> RequiredInt(const toml::table& table,
                                     const std::string_view key,
                                     const int64_t min, const int64_t max) {
    if (table.get(key) == nullptr) {
      Error(table, key, std::format("{} is required", key));
      return std::nullopt;
    }
    return Int(table, key, min, max);
  }

  template <typename Table>
  std::optional<bool> Bool(const Table& table, const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<bool> value = node->value_exact<bool>();
    if (!value) {
      Error(*node, key, "must be true or false");
    }
    return value;
  }

  std::optional<double> Double(const toml::table& table,
                               const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<double> value = node->value<double>();
    if (!value || !std::isfinite(*value) || *value < 0) {
      Error(*node, key, "must be a number of 0 or more");
      return std::nullopt;
    }
    return value;
  }

  std::optional<std::string> String(const toml::table& table,
                                    const std::string_view key) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      return std::nullopt;
    }
    const std::optional<std::string> value = node->value_exact<std::string>();
    if (!value) {
      Error(*node, key, "must be a string");
    }
    return value;
  }

  // Unix milliseconds of a TOML date and time, UTC when it has no offset
  std::optional<int64_t> Time(const toml::node& node,
                              const std::string_view key) {
    const toml::value<toml::date_time>* time = node.as_date_time();
    if (time == nullptr) {
      Error(node, key, "must be a date and time, like 2026-11-01T00:00:00Z");
      return std::nullopt;
    }
    const auto date =
        std::chrono::year_month_day(std::chrono::year(time->get().date.year),
                                    std::chrono::month(time->get().date.month),
                                    std::chrono::day(time->get().date.day));
    if (!date.ok()) {
      Error(node, key, "is not a valid date");
      return std::nullopt;
    }
    const int64_t days = std::chrono::sys_days(date).time_since_epoch().count();
    const toml::time& clock = time->get().time;
    int64_t millis =
        (((days * 24 + clock.hour) * 60 + clock.minute) * 60 + clock.second) *
            1000 +
        clock.nanosecond / 1'000'000;
    if (time->get().offset) {
      millis -= int64_t{time->get().offset->minutes} * 60'000;
    }
    return millis;
  }

  template <typename Table>
  std::optional<int64_t> Time(const Table& table, const std::string_view key) {
    const toml::node* node = table.get(key);
    return node != nullptr ? Time(*node, key) : std::nullopt;
  }

 private:
  std::string path_;
  std::vector<ErrorType>& errors_;
  std::vector<std::string>* warnings_ = nullptr;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_TOML_READER_H_
