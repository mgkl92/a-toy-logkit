#ifndef MGKL_LOGKIT_INTERNAL_BACKEND_H_
#define MGKL_LOGKIT_INTERNAL_BACKEND_H_

#include <cstdint>
#include <memory>
#include <string>

#include "mgkl/logkit/logkit.h"

namespace mgkl::logkit {

class LoggerBackend {
 public:
  virtual ~LoggerBackend() = default;

  virtual void Write(Level level, const char* file, std::uint32_t line_number,
                     const char* function_name, const std::string& message) = 0;
  virtual void Flush() = 0;
};

namespace detail {

bool InstallLogger(Level level,
                   std::unique_ptr<LoggerBackend> backend) noexcept;

}  // namespace detail

}  // namespace mgkl::logkit

#endif
