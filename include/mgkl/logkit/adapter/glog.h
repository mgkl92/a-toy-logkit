#ifndef MGKL_LOGKIT_ADAPTER_GLOG_H_
#define MGKL_LOGKIT_ADAPTER_GLOG_H_

namespace mgkl::logkit {

// Registers the "glog" adapter factory. Supported options: "log_dir".
// glog's initialization is process-wide and happens once.
void RegisterGlogAdapter();

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_GLOG_H_
