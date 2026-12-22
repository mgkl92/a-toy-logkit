#ifndef MGKL_LOGKIT_BACKEND_FANOUT_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_FANOUT_BACKEND_H_

#include <memory>
#include <utility>
#include <vector>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Forwards each record to every child backend in order.
class FanoutBackend final : public LogBackend {
 public:
  explicit FanoutBackend(
      std::vector<std::shared_ptr<LogBackend>> backends)
      : backends_(std::move(backends)) {}

  void Write(const LogRecord& record) override {
    for (const auto& backend : backends_) {
      if (backend) backend->Write(record);
    }
  }

  void Flush() override {
    for (const auto& backend : backends_) {
      if (backend) backend->Flush();
    }
  }

 private:
  std::vector<std::shared_ptr<LogBackend>> backends_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_FANOUT_BACKEND_H_
