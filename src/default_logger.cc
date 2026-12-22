#include "mgkl/logkit/default_logger.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mgkl::logkit {
namespace {

const char* BaseName(const char* path) {
  if (path == nullptr) return "";
  const char* base = path;
  for (const char* p = path; *p != '\0'; ++p) {
    if (*p == '/' || *p == '\\') base = p + 1;
  }
  return base;
}

const char* LevelColor(Level level) {
  switch (level) {
    case Level::kTrace:
      return "\x1b[90m";
    case Level::kDebug:
      return "\x1b[36m";
    case Level::kInfo:
      return "\x1b[32m";
    case Level::kWarn:
      return "\x1b[33m";
    case Level::kError:
      return "\x1b[31m";
    case Level::kCritical:
      return "\x1b[1;31m";
    case Level::kOff:
      return "";
  }
  return "";
}

std::string FormatLine(const LogRecord& record, bool color) {
  const auto seconds =
      std::chrono::time_point_cast<std::chrono::seconds>(record.timestamp);
  const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                          record.timestamp - seconds)
                          .count();
  const std::time_t time =
      std::chrono::system_clock::to_time_t(record.timestamp);
  std::tm local_tm{};
#if defined(_WIN32)
  localtime_s(&local_tm, &time);
#else
  localtime_r(&time, &local_tm);
#endif
  char time_buf[32];
  std::strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", &local_tm);

  const std::string_view time_text(time_buf);
  const std::string_view level_text = LevelToStr(record.level);
  const char* file = BaseName(record.location.file);

  if (!color) {
    return std::format("{}.{:03d} [{}] [{}:{}] {}", time_text, millis,
                       level_text, file, record.location.line,
                       record.message);
  }
  return std::format("{}.{:03d} [{}{}\x1b[0m] [{}:{}] {}", time_text,
                     millis, LevelColor(record.level), level_text, file,
                     record.location.line, record.message);
}

class CompositeBackend final : public LogBackend {
 public:
  explicit CompositeBackend(
      std::vector<std::shared_ptr<LogBackend>> backends)
      : backends_(std::move(backends)) {}

  void Write(const LogRecord& record) override {
    for (const auto& backend : backends_) {
      if (backend) backend->Write(record);
    }
  }

  void Flush() override {
    for (const auto& backend : backends_) {
      if (backend) backend->Flush();
    }
  }

 private:
  std::vector<std::shared_ptr<LogBackend>> backends_;
};

struct DefaultState {
  std::mutex mutex;
  std::atomic<std::shared_ptr<const Logger>> logger;
};

DefaultState& GetDefaultState() {
  static DefaultState state;
  return state;
}

}  // namespace

StreamBackend::StreamBackend(FILE* stream, bool color)
    : stream_(stream), color_(color) {}

void StreamBackend::Write(const LogRecord& record) {
  if (stream_ == nullptr) return;
  std::string line = FormatLine(record, color_);
  line.push_back('\n');
  std::lock_guard<std::mutex> lock(mutex_);
  std::fwrite(line.data(), 1, line.size(), stream_);
  if (record.level >= Level::kWarn) std::fflush(stream_);
}

void StreamBackend::Flush() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (stream_ != nullptr) std::fflush(stream_);
}

FileBackend::FileBackend(std::filesystem::path path)
    : path_(std::move(path)) {}

void FileBackend::OpenLocked() {
  if (file_.is_open()) return;
  file_.clear();
  file_.open(path_, std::ios::binary | std::ios::app);
}

void FileBackend::Write(const LogRecord& record) {
  std::string line = FormatLine(record, false);
  line.push_back('\n');
  std::lock_guard<std::mutex> lock(mutex_);
  OpenLocked();
  if (!file_.is_open()) {
    std::fwrite(line.data(), 1, line.size(), stderr);
    return;
  }
  file_.write(line.data(), static_cast<std::streamsize>(line.size()));
  if (record.level >= Level::kWarn) file_.flush();
}

void FileBackend::Flush() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (file_.is_open()) file_.flush();
}

Logger DefaultLogger() {
  DefaultState& state = GetDefaultState();
  std::shared_ptr<const Logger> current =
      state.logger.load(std::memory_order_acquire);
  if (current) return *current;

  std::lock_guard<std::mutex> lock(state.mutex);
  current = state.logger.load(std::memory_order_relaxed);
  if (!current) {
    current = std::make_shared<const Logger>(
        CreateDefaultLogger(LoggerConfig{}));
    state.logger.store(current, std::memory_order_release);
  }
  return *current;
}

void SetDefaultLogger(Logger logger) {
  DefaultState& state = GetDefaultState();
  std::shared_ptr<const Logger> stored =
      std::make_shared<const Logger>(std::move(logger));
  std::lock_guard<std::mutex> lock(state.mutex);
  state.logger.store(std::move(stored), std::memory_order_release);
}

Logger CreateDefaultLogger(const LoggerConfig& config) {
  std::vector<std::shared_ptr<LogBackend>> backends;
  if (config.console) {
    backends.push_back(std::make_shared<StreamBackend>(stderr, config.color));
  }
  if (config.file.has_value()) {
    backends.push_back(std::make_shared<FileBackend>(*config.file));
  }

  std::shared_ptr<LogBackend> backend;
  if (backends.empty()) {
    return Logger();
  } else if (backends.size() == 1) {
    backend = backends.front();
  } else {
    backend = std::make_shared<CompositeBackend>(std::move(backends));
  }
  return Logger(config.level, std::move(backend));
}

}  // namespace mgkl::logkit
