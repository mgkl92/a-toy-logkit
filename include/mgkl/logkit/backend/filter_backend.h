#ifndef MGKL_LOGKIT_BACKEND_FILTER_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_FILTER_BACKEND_H_

#include <memory>
#include <utility>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Drops records below |min_level| before forwarding to the wrapped backend.
// Useful for giving different outputs different verbosity under one logger.
class FilterBackend final : public LogBackend {
 public:
  FilterBackend(Level min_level, std::shared_ptr<LogBackend> backend)
      : min_level_(min_level), backend_(std::move(backend)) {}

  void Write(const LogRecord& record) override {
    if (backend_ && record.level != Level::kOff &&
        record.level >= min_level_) {
      backend_->Write(record);
    }
  }

  void Flush() override {
    if (backend_) backend_->Flush();
  }

 private:
  Level min_level_;
  std::shared_ptr<LogBackend> backend_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_FILTER_BACKEND_H_
