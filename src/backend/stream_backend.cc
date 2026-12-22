#include "mgkl/logkit/backend/stream_backend.h"

#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace mgkl::logkit {

StreamBackend::StreamBackend(FILE* stream,
                             std::shared_ptr<Formatter> formatter)
    : stream_(stream), formatter_(std::move(formatter)) {}

void StreamBackend::Write(const LogRecord& record) {
  if (stream_ == nullptr || !formatter_) return;
  std::string line = formatter_->Format(record);
  line.push_back('\n');
  std::lock_guard<std::mutex> lock(mutex_);
  std::fwrite(line.data(), 1, line.size(), stream_);
  if (record.level >= Level::kWarn) std::fflush(stream_);
}

void StreamBackend::Flush() {
  std::lock_guard<std::mutex> lock(mutex_);
  if (stream_ != nullptr) std::fflush(stream_);
}

bool IsTty(FILE* stream) noexcept {
  if (stream == nullptr) return false;
#if defined(_WIN32)
  return _isatty(_fileno(stream)) != 0;
#else
  return isatty(fileno(stream)) != 0;
#endif
}

}  // namespace mgkl::logkit
