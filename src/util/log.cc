#include "util/log.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <mutex>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
#ifdef _WIN32
#include <psapi.h>
#endif

namespace lonems::util {
namespace {

namespace fs = std::filesystem;

constexpr size_t kMaxPendingBytes = size_t{8} * 1024 * 1024;
constexpr size_t kMaxIdleBatchCapacity = size_t{256} * 1024;
constexpr size_t kCrashLineCapacity = 512;
constexpr int kCrashLockAttempts = 200;
constexpr auto kMemoryReportInterval = std::chrono::minutes(5);
constexpr std::string_view kLogFileName = "LoneMS.log";
constexpr std::string_view kPreviousLogFileName = "LoneMS.previous.log";
constexpr double kBytesPerMiB = 1024.0 * 1024.0;

struct MemoryUsage {
  uint64_t private_bytes = 0;
  uint64_t resident_bytes = 0;
};

MemoryUsage ReadMemoryUsage() {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS_EX counters{};
  if (K32GetProcessMemoryInfo(
          GetCurrentProcess(),
          reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
          sizeof(counters)) == 0) {
    return {};
  }
  return {.private_bytes = counters.PrivateUsage,
          .resident_bytes = counters.WorkingSetSize};
#else
  size_t pages = 0;
  size_t resident = 0;
  std::ifstream statm("/proc/self/statm");
  if (!(statm >> pages >> resident)) {
    pages = 0;
    resident = 0;
  }
  const auto page_size = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
  return {.private_bytes = pages * page_size,
          .resident_bytes = resident * page_size};
#endif
}

std::string_view LevelTag(const LogLevel level, const bool colored) {
  switch (level) {
    case LogLevel::kDebug:
      return colored ? "\x1b[90m[DEBUG]\x1b[0m" : "[DEBUG]";
    case LogLevel::kInfo:
      return colored ? "\x1b[32m[INFO]\x1b[0m" : "[INFO]";
    case LogLevel::kWarn:
      return colored ? "\x1b[33m[WARN]\x1b[0m" : "[WARN]";
    case LogLevel::kError:
      return colored ? "\x1b[31m[ERROR]\x1b[0m" : "[ERROR]";
  }
  return "";
}

std::string FormatLine(const LogLevel level, const std::string_view message,
                       const bool colored) {
  const auto now = std::chrono::floor<std::chrono::milliseconds>(
      std::chrono::system_clock::now());
  return std::format("{:%T} {} {}\n", now, LevelTag(level, colored), message);
}

void WriteAndFlush(std::FILE* stream, const std::string_view text) {
  if (text.empty()) {
    return;
  }
  std::fwrite(text.data(), 1, text.size(), stream);
  std::fflush(stream);
}

void WriteAndFlush(std::ofstream& stream, const std::string_view text) {
  if (!stream.is_open() || text.empty()) {
    return;
  }
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
  stream.flush();
}

class AsyncLogger {
 public:
  AsyncLogger() : writer_([this](const std::stop_token& stop) { Run(stop); }) {}

  ~AsyncLogger() {
    writer_.request_stop();
    ready_.notify_one();
    writer_.join();
  }

  AsyncLogger(const AsyncLogger&) = delete;
  AsyncLogger& operator=(const AsyncLogger&) = delete;
  AsyncLogger(AsyncLogger&&) = delete;
  AsyncLogger& operator=(AsyncLogger&&) = delete;

  void Push(const std::string_view console_line,
            const std::string_view file_line) {
    {
      const std::scoped_lock lock(mutex_);
      if (file_pending_.size() + file_line.size() > kMaxPendingBytes) {
        ++dropped_lines_;
        return;
      }
      console_pending_ += console_line;
      file_pending_ += file_line;
    }
    ready_.notify_one();
  }

  bool OpenFile(const fs::path& path) {
    const std::scoped_lock lock(file_mutex_);
    if (file_.is_open()) {
      return true;
    }
    file_.open(path, std::ios::out | std::ios::trunc | std::ios::binary);
#ifndef _WIN32
    if (file_.is_open()) {
      file_descriptor_ = open(path.c_str(), O_WRONLY | O_APPEND | O_CLOEXEC);
    }
#endif
    return file_.is_open();
  }

  // Runs inside a crashing thread, so it waits a bounded time for each lock
  void FlushForCrash(const std::string_view line) {
    std::string console_text;
    std::string file_text;
    if (const std::unique_lock lock = TryLockForCrash(mutex_);
        lock.owns_lock()) {
      console_text.swap(console_pending_);
      file_text.swap(file_pending_);
    }
    console_text += line;
    file_text += line;
    WriteAndFlush(stdout, console_text);
    if (const std::unique_lock lock = TryLockForCrash(file_mutex_);
        lock.owns_lock()) {
      WriteAndFlush(file_, file_text);
    }
  }

  [[nodiscard]] int file_descriptor() const { return file_descriptor_; }

 private:
  static std::unique_lock<std::mutex> TryLockForCrash(std::mutex& mutex) {
    std::unique_lock lock(mutex, std::try_to_lock);
    for (int attempt = 0; !lock.owns_lock() && attempt < kCrashLockAttempts;
         ++attempt) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      static_cast<void>(lock.try_lock());
    }
    return lock;
  }

  void Run(const std::stop_token& stop) {
    std::string console_batch;
    std::string file_batch;
    auto next_memory_report =
        std::chrono::steady_clock::now() + kMemoryReportInterval;
    while (true) {
      uint64_t dropped = 0;
      {
        std::unique_lock lock(mutex_);
        ready_.wait_until(lock, stop, next_memory_report,
                          [this] { return !file_pending_.empty(); });
        console_batch.swap(console_pending_);
        file_batch.swap(file_pending_);
        dropped = std::exchange(dropped_lines_, 0);
      }
      if (dropped != 0) {
        const std::string warning = std::format(
            "[WARN] log output fell behind, {} lines dropped\n", dropped);
        console_batch += warning;
        file_batch += warning;
      }
      if (std::chrono::steady_clock::now() >= next_memory_report) {
        next_memory_report += kMemoryReportInterval;
        const MemoryUsage usage = ReadMemoryUsage();
        file_batch += FormatLine(
            LogLevel::kDebug,
            std::format(
                "Memory: {:.1f} MiB private, {:.1f} MiB resident.",
                static_cast<double>(usage.private_bytes) / kBytesPerMiB,
                static_cast<double>(usage.resident_bytes) / kBytesPerMiB),
            false);
      }
      WriteAndFlush(stdout, console_batch);
      {
        const std::scoped_lock lock(file_mutex_);
        WriteAndFlush(file_, file_batch);
      }
      for (std::string* batch : {&console_batch, &file_batch}) {
        batch->clear();
        if (batch->capacity() > kMaxIdleBatchCapacity) {
          batch->shrink_to_fit();
        }
      }
      if (stop.stop_requested()) {
        const std::scoped_lock lock(mutex_);
        if (file_pending_.empty()) {
          return;
        }
      }
    }
  }

  std::mutex mutex_;
  std::condition_variable_any ready_;
  std::string console_pending_;
  std::string file_pending_;
  uint64_t dropped_lines_ = 0;
  std::mutex file_mutex_;
  std::ofstream file_;
  int file_descriptor_ = -1;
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

AsyncLogger& Logger() {
  static AsyncLogger logger;
  return logger;
}

template <typename... Args>
std::string_view FormatCrashLine(std::array<char, kCrashLineCapacity>& buffer,
                                 std::format_string<Args...> format,
                                 Args&&... args) {
  const auto result = std::format_to_n(buffer.data(), buffer.size() - 1, format,
                                       std::forward<Args>(args)...);
  return {buffer.data(), static_cast<size_t>(result.out - buffer.data())};
}

void OnTerminate() {
  std::string reason = "no active exception";
  if (const std::exception_ptr current = std::current_exception()) {
    try {
      std::rethrow_exception(current);
    } catch (const std::exception& error) {
      reason = error.what();
    } catch (...) {
      reason = "unknown exception";
    }
  }
  Logger().FlushForCrash(
      FormatLine(LogLevel::kError,
                 std::format("Fatal: terminate called ({}).", reason), false));
  std::abort();
}

#ifdef _WIN32
LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* info) {
  std::array<char, kCrashLineCapacity> buffer{};
  const EXCEPTION_RECORD& record = *info->ExceptionRecord;
  Logger().FlushForCrash(FormatCrashLine(
      buffer, "[ERROR] Fatal: unhandled exception 0x{:08X} at {}.\n",
      static_cast<uint32_t>(record.ExceptionCode), record.ExceptionAddress));
  return EXCEPTION_CONTINUE_SEARCH;
}
#else
// Only write() is async-signal-safe, so the line skips the logger's buffers
void OnFatalSignal(const int signal_number) {
  std::array<char, kCrashLineCapacity> buffer{};
  const std::string_view line =
      FormatCrashLine(buffer, "[ERROR] Fatal: signal {}.\n", signal_number);
  for (const int descriptor : {STDOUT_FILENO, Logger().file_descriptor()}) {
    if (descriptor >= 0) {
      [[maybe_unused]] const ssize_t written =
          write(descriptor, line.data(), line.size());
    }
  }
  std::signal(signal_number, SIG_DFL);
  std::raise(signal_number);
}
#endif

}  // namespace

void WriteLogLine(const LogLevel level, const std::string_view message) {
  static const bool colored = EnableTerminalColors();
  const std::string file_line = FormatLine(level, message, false);
  if (level == LogLevel::kDebug) {
    Logger().Push({}, file_line);
    return;
  }
  Logger().Push(colored ? FormatLine(level, message, true) : file_line,
                file_line);
}

fs::path LogDirectoryFromEnvironment() {
  const char* value = std::getenv("LONEMS_LOG_DIR");
  if (value != nullptr && *value != '\0') {
    return value;
  }
  return LONEMS_LOG_DIR;
}

void OpenLogFile(const fs::path& directory) {
  std::error_code error;
  fs::create_directories(directory, error);
  const fs::path path = directory / kLogFileName;
  if (fs::exists(path, error)) {
    const fs::path previous = directory / kPreviousLogFileName;
    fs::remove(previous, error);
    fs::rename(path, previous, error);
  }
  if (!Logger().OpenFile(path)) {
    LogWarn("Could not open the log file {}.", path.generic_string());
    return;
  }
  LogInfo("Logging to {}.", path.generic_string());
}

void InstallCrashLogging() {
  std::set_terminate(OnTerminate);
#ifdef _WIN32
  SetUnhandledExceptionFilter(OnUnhandledException);
#else
  for (const int signal_number : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) {
    std::signal(signal_number, OnFatalSignal);
  }
#endif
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
