#ifndef MGKL_LOGKIT_ADAPTERS_GLOG_BACKEND_H_
#define MGKL_LOGKIT_ADAPTERS_GLOG_BACKEND_H_

#include <glog/logging.h>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Adapts glog. glog has no trace/debug severity levels, so trace and debug
// are mapped to INFO. Critical is mapped to ERROR to avoid terminating the
// process from the logging path.
class GlogBackend final : public LogBackend {
 public:
  void Write(const LogRecord& record) override;
  void Flush() override;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTERS_GLOG_BACKEND_H_
