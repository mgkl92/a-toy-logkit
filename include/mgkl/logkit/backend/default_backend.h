#ifndef MGKL_LOGKIT_DEFAULT_BACKEND_H_
#define MGKL_LOGKIT_DEFAULT_BACKEND_H_

#include <filesystem>
#include <optional>

#include "mgkl/logkit/logkit.h"

namespace mgkl::logkit {

struct DefaultConfig {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
};

template <>
struct LoggerInit<DefaultConfig> {
  static bool Run(const DefaultConfig& cfg) noexcept;
};

}  // namespace mgkl::logkit

#endif
