#ifndef MGKL_LOGKIT_DEFAULT_BACKEND_H_
#define MGKL_LOGKIT_DEFAULT_BACKEND_H_

#include <filesystem>
#include <optional>

#include "mgkl/logkit/logger.h"
#include "mgkl/logkit/logger_factory.h"

namespace mgkl::logkit {

struct DefaultConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
};

template <>
struct LoggerFactory<DefaultConfig> {
  static std::optional<Logger> Create(const DefaultConfig& config) noexcept;
};

}  // namespace mgkl::logkit

#endif
