#ifndef MGKL_LOGKIT_BACKEND_ASYNC_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_ASYNC_BACKEND_H_

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Decorator that moves writes onto a single background thread through a
// bounded queue. When the queue is full new records are dropped and counted.
// Flush() waits until records queued before the call have been handed to the
// wrapped backend, then flushes it.
class AsyncBackend final : public LogBackend {
 public:
  AsyncBackend(std::shared_ptr<LogBackend> backend, std::size_t capacity);
  ~AsyncBackend() override;

  void Write(const LogRecord& record) override;
  void Flush() override;

  std::uint64_t DroppedCount() const noexcept;

 private:
  void WorkerLoop();

  std::shared_ptr<LogBackend> backend_;
  const std::size_t capacity_;

  std::mutex mutex_;
  std::condition_variable cv_;
  std::condition_variable flushed_cv_;
  std::deque<LogRecord> queue_;
  bool stop_ = false;
  bool busy_ = false;
  std::thread worker_;
  std::atomic<std::uint64_t> dropped_{0};
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_ASYNC_BACKEND_H_
