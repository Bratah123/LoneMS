#include "util/log.h"

#include <chrono>
#include <condition_variable>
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
      pending_ += line;
    }
    ready_.notify_one();
  }

 private:
  void Run(const std::stop_token& stop) {
    std::string batch;
    while (true) {
      {
        std::unique_lock lock(mutex_);
        ready_.wait(lock, stop, [this] { return !pending_.empty(); });
        batch.swap(pending_);
      }
      if (!batch.empty()) {
        std::fwrite(batch.data(), 1, batch.size(), stdout);
        std::fflush(stdout);
        batch.clear();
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

std::string_view LevelTag(LogLevel level, bool colored) {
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

void WriteLogLine(LogLevel level, std::string_view message) {
  static const bool colored = EnableTerminalColors();
  const auto now = std::chrono::floor<std::chrono::milliseconds>(
      std::chrono::system_clock::now());
  Logger().Push(
      std::format("{:%T} {} {}\n", now, LevelTag(level, colored), message));
}

std::string HexDump(std::span<const uint8_t> bytes) {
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
