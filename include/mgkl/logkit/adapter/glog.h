#ifndef MGKL_LOGKIT_ADAPTER_GLOG_H_
#define MGKL_LOGKIT_ADAPTER_GLOG_H_

#include "mgkl/logkit/log.h"

namespace mgkl::logkit {

// Creates a glog-backed logger from the common config. Supported options:
// "log_dir". glog's initialization is process-wide and happens once.
Logger CreateGlogLogger(const Config& config);

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_GLOG_H_
