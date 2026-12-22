#ifndef MGKL_LOGKIT_TESTING_RECORDING_BACKEND_H_
#define MGKL_LOGKIT_TESTING_RECORDING_BACKEND_H_

#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Thread-safe in-memory backend for tests.
class RecordingBackend final : public LogBackend {
 public:
  void Write(const LogRecord& record) override {
    std::lock_guard<std::mutex> lock(mutex_);
    records_.push_back(record);
  }

  void Flush() override {}

  std::vector<LogRecord> Records() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return records_;
  }

  std::vector<std::string> Messages() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> messages;
    messages.reserve(records_.size());
    for (const LogRecord& record : records_) {
      messages.push_back(record.message);
    }
    return messages;
  }

  void Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    records_.clear();
  }

 private:
  mutable std::mutex mutex_;
  std::vector<LogRecord> records_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_TESTING_RECORDING_BACKEND_H_
