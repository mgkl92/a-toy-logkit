#ifndef MGKL_LOGKIT_BACKEND_NULL_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_NULL_BACKEND_H_

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Discards every record.
class NullBackend final : public LogBackend {
 public:
  void Write(const LogRecord&) override {}
  void Flush() override {}
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_NULL_BACKEND_H_
