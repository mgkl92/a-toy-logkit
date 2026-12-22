#include "mgkl/logkit/default_logger.h"

#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

#include "mgkl/logkit/backend/async_backend.h"
#include "mgkl/logkit/backend/fanout_backend.h"
#include "mgkl/logkit/backend/null_backend.h"
#include "mgkl/logkit/backend/rotating_file_backend.h"
#include "mgkl/logkit/backend/stream_backend.h"
#include "mgkl/logkit/formatter/text_formatter.h"

namespace mgkl::logkit {
namespace {

bool ResolveColor(ColorMode mode, FILE* stream) {
  switch (mode) {
    case ColorMode::kAlways:
      return true;
    case ColorMode::kNever:
      return false;
    case ColorMode::kAuto:
      return IsTty(stream);
  }
  return false;
}

}  // namespace

Logger CreateDefaultLogger(const LoggerConfig& config) {
  std::vector<std::shared_ptr<LogBackend>> backends;
  if (config.console) {
    const bool color = ResolveColor(config.color, stderr);
    backends.push_back(std::make_shared<StreamBackend>(
        stderr, std::make_shared<TextFormatter>(color)));
  }
  if (config.file.has_value()) {
    backends.push_back(std::make_shared<RotatingFileBackend>(
        *config.file, config.max_file_bytes, config.max_files,
        std::make_shared<TextFormatter>(false)));
  }

  std::shared_ptr<LogBackend> backend;
  if (backends.empty()) {
    backend = std::make_shared<NullBackend>();
  } else if (backends.size() == 1) {
    backend = backends.front();
  } else {
    backend = std::make_shared<FanoutBackend>(std::move(backends));
  }

  if (config.async) {
    backend = std::make_shared<AsyncBackend>(
        std::move(backend), config.async_queue_capacity);
  }
  return Logger("", config.level, std::move(backend));
}

}  // namespace mgkl::logkit
