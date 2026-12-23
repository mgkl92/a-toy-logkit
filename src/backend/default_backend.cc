#include "mgkl/logkit/backend/default_backend.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "internal/backend.h"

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

std::string FormatLine(Level level, const char* file, std::uint32_t line_number,
                       const std::string& message, bool color) {
  const auto timestamp = std::chrono::system_clock::now();
  const auto seconds =
      std::chrono::time_point_cast<std::chrono::seconds>(timestamp);
  const auto millis =
      std::chrono::duration_cast<std::chrono::milliseconds>(timestamp - seconds)
          .count();
  const std::time_t time = std::chrono::system_clock::to_time_t(timestamp);
  std::tm local_tm{};
#if defined(_WIN32)
  localtime_s(&local_tm, &time);
#else
  localtime_r(&time, &local_tm);
#endif
  char time_buf[32];
  std::strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", &local_tm);

  const std::string_view time_text(time_buf);
  const std::string_view level_text = LevelToStr(level);
  const char* base_file = BaseName(file);

  if (!color) {
    return std::format("{}.{:03d} [{}] [{}:{}] {}", time_text, millis,
                       level_text, base_file, line_number, message);
  }
  return std::format("{}.{:03d} [{}{}\x1b[0m] [{}:{}] {}", time_text, millis,
                     LevelColor(level), level_text, base_file, line_number,
                     message);
}

class StreamBackend final : public LoggerBackend {
 public:
  explicit StreamBackend(FILE* stream, bool color = false)
      : stream_(stream), color_(color) {}

  void Write(Level level, const char* file, std::uint32_t line_number,
             const char*, const std::string& message) override {
    if (stream_ == nullptr) return;
    std::string line = FormatLine(level, file, line_number, message, color_);
    line.push_back('\n');
    std::lock_guard<std::mutex> lock(mutex_);
    std::fwrite(line.data(), 1, line.size(), stream_);
    if (level >= Level::kWarn) std::fflush(stream_);
  }

  void Flush() override {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stream_ != nullptr) std::fflush(stream_);
  }

 private:
  FILE* stream_;
  bool color_;
  std::mutex mutex_;
};

class FileBackend final : public LoggerBackend {
 public:
  explicit FileBackend(std::filesystem::path path) : path_(std::move(path)) {}

  void Write(Level level, const char* file, std::uint32_t line_number,
             const char*, const std::string& message) override {
    std::string line = FormatLine(level, file, line_number, message, false);
    line.push_back('\n');
    std::lock_guard<std::mutex> lock(mutex_);
    OpenLocked();
    if (!file_.is_open()) {
      std::fwrite(line.data(), 1, line.size(), stderr);
      return;
    }
    file_.write(line.data(), static_cast<std::streamsize>(line.size()));
    if (level >= Level::kWarn) file_.flush();
  }

  void Flush() override {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_.is_open()) file_.flush();
  }

 private:
  void OpenLocked() {
    if (file_.is_open()) return;
    file_.clear();
    file_.open(path_, std::ios::binary | std::ios::app);
  }

  std::filesystem::path path_;
  std::ofstream file_;
  std::mutex mutex_;
};

class CompositeBackend final : public LoggerBackend {
 public:
  explicit CompositeBackend(
      std::vector<std::unique_ptr<LoggerBackend>> backends)
      : backends_(std::move(backends)) {}

  void Write(Level level, const char* file, std::uint32_t line_number,
             const char* function_name, const std::string& message) override {
    for (const auto& backend : backends_) {
      if (backend) {
        backend->Write(level, file, line_number, function_name, message);
      }
    }
  }

  void Flush() override {
    for (const auto& backend : backends_) {
      if (backend) backend->Flush();
    }
  }

 private:
  std::vector<std::unique_ptr<LoggerBackend>> backends_;
};

}  // namespace

bool LoggerInit<DefaultConfig>::Run(const DefaultConfig& cfg) noexcept {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
  try {
#endif
    std::vector<std::unique_ptr<LoggerBackend>> backends;
    if (cfg.console) {
      backends.push_back(std::make_unique<StreamBackend>(stderr, cfg.color));
    }
    if (cfg.file.has_value()) {
      backends.push_back(std::make_unique<FileBackend>(*cfg.file));
    }

    if (backends.empty()) {
      return false;
    }
    std::unique_ptr<LoggerBackend> backend;
    if (backends.size() == 1) {
      backend = std::move(backends.front());
    } else {
      backend = std::make_unique<CompositeBackend>(std::move(backends));
    }
    return detail::InstallLogger(cfg.level, std::move(backend));
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
  } catch (...) {
    return false;
  }
#endif
}

}  // namespace mgkl::logkit
