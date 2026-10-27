#include "util/log.h"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <iterator>
#include <mutex>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace lonems::util {
namespace {

constexpr size_t kMaxPendingBytes = size_t{8} * 1024 * 1024;
constexpr size_t kMaxIdleBatchCapacity = size_t{256} * 1024;

class AsyncLogger {
 public:
  AsyncLogger() : writer_([this](const std::stop_token& stop) { Run(stop); }) {}

  ~AsyncLogger() {
    writer_.request_stop();
    ready_.notify_one();
  }

  AsyncLogger(const AsyncLogger&) = delete;
  AsyncLogger& operator=(const AsyncLogger&) = delete;
  AsyncLogger(AsyncLogger&&) = delete;
  AsyncLogger& operator=(AsyncLogger&&) = delete;

  void Push(const std::string& line) {
    {
      const std::scoped_lock lock(mutex_);
      if (pending_.size() + line.size() > kMaxPendingBytes) {
        ++dropped_lines_;
        return;
      }
      pending_ += line;
    }
    ready_.notify_one();
  }

 private:
  void Run(const std::stop_token& stop) {
    std::string batch;
    uint64_t dropped = 0;
    while (true) {
      {
        std::unique_lock lock(mutex_);
        ready_.wait(lock, stop, [this] { return !pending_.empty(); });
        batch.swap(pending_);
        dropped = std::exchange(dropped_lines_, 0);
      }
      if (dropped != 0) {
        batch += std::format(
            "[WARN] log output fell behind, {} lines dropped\n", dropped);
      }
      if (!batch.empty()) {
        std::fwrite(batch.data(), 1, batch.size(), stdout);
        std::fflush(stdout);
        batch.clear();
        if (batch.capacity() > kMaxIdleBatchCapacity) {
          batch.shrink_to_fit();
        }
      }
      if (stop.stop_requested()) {
        const std::scoped_lock lock(mutex_);
        if (pending_.empty()) {
          return;
        }
      }
    }
  }

  std::mutex mutex_;
  std::condition_variable_any ready_;
  std::string pending_;
  uint64_t dropped_lines_ = 0;
  std::jthread writer_;
};

bool EnableTerminalColors() {
#ifdef _WIN32
  if (_isatty(_fileno(stdout)) == 0) {
    return false;
  }
  void* const console = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD mode = 0;
  return GetConsoleMode(console, &mode) != 0 &&
         SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) !=
             0;
#else
  return isatty(fileno(stdout)) != 0;
#endif
}

std::string_view LevelTag(const LogLevel level, const bool colored) {
  switch (level) {
    case LogLevel::kInfo:
      return colored ? "\x1b[32m[INFO]\x1b[0m" : "[INFO]";
    case LogLevel::kWarn:
      return colored ? "\x1b[33m[WARN]\x1b[0m" : "[WARN]";
    case LogLevel::kError:
      return colored ? "\x1b[31m[ERROR]\x1b[0m" : "[ERROR]";
  }
  return "";
}

AsyncLogger& Logger() {
  static AsyncLogger logger;
  return logger;
}

}  // namespace

void WriteLogLine(const LogLevel level, const std::string_view message) {
  static const bool colored = EnableTerminalColors();
  const auto now = std::chrono::floor<std::chrono::milliseconds>(
      std::chrono::system_clock::now());
  Logger().Push(
      std::format("{:%T} {} {}\n", now, LevelTag(level, colored), message));
}

std::string HexDump(const std::span<const uint8_t> bytes) {
  std::string dump;
  dump.reserve(bytes.size() * 3);
  for (const uint8_t byte : bytes) {
    if (!dump.empty()) {
      dump.push_back(' ');
    }
    std::format_to(std::back_inserter(dump), "{:02X}", byte);
  }
  return dump;
}

}  // namespace lonems::util
