#ifndef MGKL_LOGKIT_ADAPTERS_SPDLOG_BACKEND_H_
#define MGKL_LOGKIT_ADAPTERS_SPDLOG_BACKEND_H_

#include <memory>

#include <spdlog/spdlog.h>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Adapts an existing spdlog logger to mgkl::logkit. The adapter only maps
// fields and levels; sinks, formatters, rotation and lifetime stay owned by
// spdlog. Set the spdlog logger's level to trace (or off filtering) so
// mgkl::logkit's frontend level check is the only filter.
class SpdlogBackend final : public LogBackend {
 public:
  explicit SpdlogBackend(std::shared_ptr<spdlog::logger> logger);

  void Write(const LogRecord& record) override;
  void Flush() override;

 private:
  std::shared_ptr<spdlog::logger> logger_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTERS_SPDLOG_BACKEND_H_
