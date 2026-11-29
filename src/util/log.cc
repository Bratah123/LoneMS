#include "util/log.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <mutex>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

#include "util/log_file.h"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>

#include <csignal>
#endif
#ifdef _WIN32
#include <psapi.h>
#endif

#include "util/ascii.h"
#include "util/numeric.h"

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
constexpr std::string_view kRotatedLogFileName = "LoneMS.rotated.log";
// Bounds the disk a busy server's packet log can take
constexpr uint64_t kMaxLogFileBytes = uint64_t{1} << 30U;

bool FileLoggingEnabled() {
  static const bool enabled = [] {
    const char* value = std::getenv("LONEMS_LOG_FILE");
    return value == nullptr || std::string_view(value) != "0";
  }();
  return enabled;
}

struct FileLogLevelConfig {
  LogLevel level = LogLevel::kDebug;
  bool invalid = false;
};

FileLogLevelConfig ReadFileLogLevelConfig() noexcept {
  static const FileLogLevelConfig config = [] noexcept {
    const char* value = std::getenv("LONEMS_LOG_FILE_LEVEL");
    if (value == nullptr) {
      return FileLogLevelConfig{};
    }
    const std::string_view trimmed = TrimAscii(value);
    if (trimmed.empty() || EqualsIgnoreCase(trimmed, "debug")) {
      return FileLogLevelConfig{.level = LogLevel::kDebug};
    }
    if (EqualsIgnoreCase(trimmed, "info")) {
      return FileLogLevelConfig{.level = LogLevel::kInfo};
    }
    if (EqualsIgnoreCase(trimmed, "warn") ||
        EqualsIgnoreCase(trimmed, "warning")) {
      return FileLogLevelConfig{.level = LogLevel::kWarn};
    }
    if (EqualsIgnoreCase(trimmed, "error")) {
      return FileLogLevelConfig{.level = LogLevel::kError};
    }
    return FileLogLevelConfig{.level = LogLevel::kDebug, .invalid = true};
  }();
  return config;
}

LogLevel FileLogLevel() noexcept { return ReadFileLogLevelConfig().level; }

std::string_view LevelName(const LogLevel level) noexcept {
  switch (level) {
    case LogLevel::kDebug:
      return "debug";
    case LogLevel::kInfo:
      return "info";
    case LogLevel::kWarn:
      return "warn";
    case LogLevel::kError:
      return "error";
  }
  return "debug";
}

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

using LineStamp = std::array<char, 12>;

// HH:MM:SS.mmm in UTC, the same text as {:%T} on a millisecond time point
LineStamp MakeLineStamp() {
  constexpr int64_t kMillisPerDay = 86'400'000;
  const int64_t millis =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch())
          .count() %
      kMillisPerDay;
  const auto put = [](char* out, const int64_t value) {
    out[0] = static_cast<char>('0' + value / 10);
    out[1] = static_cast<char>('0' + value % 10);
  };
  LineStamp stamp{};
  put(stamp.data(), millis / 3'600'000);
  stamp[2] = ':';
  put(stamp.data() + 3, millis / 60'000 % 60);
  stamp[5] = ':';
  put(stamp.data() + 6, millis / 1000 % 60);
  stamp[8] = '.';
  stamp[9] = static_cast<char>('0' + millis % 1000 / 100);
  put(stamp.data() + 10, millis % 100);
  return stamp;
}

std::string FormatLine(const LineStamp& stamp, const LogLevel level,
                       const std::string_view message, const bool colored) {
  const std::string_view tag = LevelTag(level, colored);
  std::string line;
  line.reserve(stamp.size() + tag.size() + message.size() + 3);
  line.append(stamp.data(), stamp.size());
  line.push_back(' ');
  line.append(tag);
  line.push_back(' ');
  line.append(message);
  line.push_back('\n');
  return line;
}

std::string FormatLine(const LogLevel level, const std::string_view message,
                       const bool colored) {
  return FormatLine(MakeLineStamp(), level, message, colored);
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
      if (file_pending_.size() + file_line.size() > kMaxPendingBytes ||
          console_pending_.size() + console_line.size() > kMaxPendingBytes) {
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
    path_ = path;
    return OpenFileLocked();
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

  bool OpenFileLocked() {
    file_.open(path_, std::ios::out | std::ios::trunc | std::ios::binary);
    file_bytes_ = 0;
#ifndef _WIN32
    if (file_.is_open()) {
      file_descriptor_ = open(path_.c_str(), O_WRONLY | O_APPEND | O_CLOEXEC);
    }
#endif
    return file_.is_open();
  }

  void RotateFileLocked() {
    file_.close();
#ifndef _WIN32
    if (file_descriptor_ >= 0) {
      close(std::exchange(file_descriptor_, -1));
    }
#endif
    std::error_code error;
    const fs::path rotated = path_.parent_path() / kRotatedLogFileName;
    fs::remove(rotated, error);
    fs::rename(path_, rotated, error);
    static_cast<void>(OpenFileLocked());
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
        ready_.wait_until(lock, stop, next_memory_report, [this] {
          return !file_pending_.empty() || !console_pending_.empty();
        });
        console_batch.swap(console_pending_);
        file_batch.swap(file_pending_);
        dropped = std::exchange(dropped_lines_, 0);
      }
      if (dropped != 0) {
        const std::string warning = std::format(
            "[WARN] log output fell behind, {} lines dropped\n", dropped);
        console_batch += warning;
        if (FileLoggingEnabled() && FileLogLevel() <= LogLevel::kWarn) {
          file_batch += warning;
        }
      }
      if (std::chrono::steady_clock::now() >= next_memory_report) {
        next_memory_report += kMemoryReportInterval;
        if (FileLoggingEnabled() && FileLogLevel() <= LogLevel::kDebug) {
          const MemoryUsage usage = ReadMemoryUsage();
          file_batch += FormatLine(
              LogLevel::kDebug,
              std::format("Memory: {:.1f} MiB private, {:.1f} MiB resident.",
                          BytesToMiB(usage.private_bytes),
                          BytesToMiB(usage.resident_bytes)),
              false);
        }
      }
      WriteAndFlush(stdout, console_batch);
      {
        const std::scoped_lock lock(file_mutex_);
        WriteAndFlush(file_, file_batch);
        file_bytes_ += file_batch.size();
        if (file_.is_open() && file_bytes_ > kMaxLogFileBytes) {
          RotateFileLocked();
        }
      }
      for (std::string* batch : {&console_batch, &file_batch}) {
        batch->clear();
        if (batch->capacity() > kMaxIdleBatchCapacity) {
          batch->shrink_to_fit();
        }
      }
      if (stop.stop_requested()) {
        const std::scoped_lock lock(mutex_);
        if (file_pending_.empty() && console_pending_.empty()) {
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
  fs::path path_;
  uint64_t file_bytes_ = 0;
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
// The module offset plus the PE ImageBase is what addr2line takes, ASLR or not
LONG WINAPI OnUnhandledException(EXCEPTION_POINTERS* info) {
  std::array<char, kCrashLineCapacity> buffer{};
  const EXCEPTION_RECORD& record = *info->ExceptionRecord;
  std::array<char, MAX_PATH> module_path{};
  std::string_view module_name = "unknown module";
  uintptr_t offset = reinterpret_cast<uintptr_t>(record.ExceptionAddress);
  HMODULE module = nullptr;
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                             GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         static_cast<LPCSTR>(record.ExceptionAddress),
                         &module) != 0) {
    const DWORD length = GetModuleFileNameA(
        module, module_path.data(), static_cast<DWORD>(module_path.size()));
    const std::string_view path(module_path.data(), length);
    module_name = path.substr(path.find_last_of("\\/") + 1);
    offset -= reinterpret_cast<uintptr_t>(module);
  }
  Logger().FlushForCrash(FormatCrashLine(
      buffer,
      "[ERROR] Fatal: unhandled exception 0x{:08X} at {} ({}+0x{:X}).\n",
      static_cast<uint32_t>(record.ExceptionCode), record.ExceptionAddress,
      module_name, offset));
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

bool IsLogLevelEnabled(const LogLevel level) noexcept {
  if (level != LogLevel::kDebug) {
    return true;
  }
  return FileLoggingEnabled() && FileLogLevel() <= LogLevel::kDebug;
}

void WriteLogLine(const LogLevel level, const std::string_view message) {
  const bool write_file = FileLoggingEnabled() && level >= FileLogLevel();
  const bool write_console = level != LogLevel::kDebug;
  if (!write_file && !write_console) {
    return;
  }
  static const bool colored = EnableTerminalColors();
  const LineStamp stamp = MakeLineStamp();
  const std::string file_line = FormatLine(stamp, level, message, false);
  if (!write_console) {
    Logger().Push({}, file_line);
    return;
  }
  Logger().Push(colored ? FormatLine(stamp, level, message, true) : file_line,
                write_file ? std::string_view(file_line) : std::string_view{});
}

fs::path LogDirectoryFromEnvironment() {
  const char* value = std::getenv("LONEMS_LOG_DIR");
  if (value != nullptr && *value != '\0') {
    return value;
  }
  return LONEMS_LOG_DIR;
}

void OpenLogFile(const fs::path& directory) {
  if (!FileLoggingEnabled()) {
    return;
  }
  const FileLogLevelConfig level_config = ReadFileLogLevelConfig();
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
  LogInfo("Logging to {} (level {}).", path.generic_string(),
          LevelName(level_config.level));
  if (level_config.invalid) {
    const char* raw = std::getenv("LONEMS_LOG_FILE_LEVEL");
    LogWarn("Unknown LONEMS_LOG_FILE_LEVEL '{}'; using debug.",
            raw != nullptr ? TrimAscii(raw) : std::string_view{});
  }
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
  constexpr std::string_view kDigits = "0123456789ABCDEF";
  if (bytes.empty()) {
    return {};
  }
  std::string dump(bytes.size() * 3 - 1, ' ');
  for (size_t index = 0; index < bytes.size(); ++index) {
    dump[index * 3] = kDigits[bytes[index] >> 4U];
    dump[index * 3 + 1] = kDigits[bytes[index] & 0xFU];
  }
  return dump;
}

}  // namespace lonems::util
