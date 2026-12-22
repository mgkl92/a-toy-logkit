#ifndef MGKL_LOGKIT_ADAPTER_SPDLOG_H_
#define MGKL_LOGKIT_ADAPTER_SPDLOG_H_

namespace mgkl::logkit {

// Registers the "spdlog" adapter factory. Supported options:
// "pattern", "max_files", and "max_file_size". Unknown options are ignored.
void RegisterSpdlogAdapter();

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_SPDLOG_H_
