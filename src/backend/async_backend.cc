#include "mgkl/logkit/backend/async_backend.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>

namespace mgkl::logkit {

AsyncBackend::AsyncBackend(std::shared_ptr<LogBackend> backend,
                           std::size_t capacity)
    : backend_(std::move(backend)),
      capacity_(capacity == 0 ? 1 : capacity) {
  worker_ = std::thread(&AsyncBackend::WorkerLoop, this);
}

AsyncBackend::~AsyncBackend() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    stop_ = true;
  }
  cv_.notify_all();
  if (worker_.joinable()) worker_.join();
  if (backend_) backend_->Flush();
}

void AsyncBackend::Write(const LogRecord& record) {
  if (!backend_) return;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stop_) return;
    if (queue_.size() >= capacity_) {
      dropped_.fetch_add(1, std::memory_order_relaxed);
      return;
    }
    queue_.push_back(record);
  }
  cv_.notify_one();
}

void AsyncBackend::Flush() {
  {
    std::unique_lock<std::mutex> lock(mutex_);
    flushed_cv_.wait(lock, [this] { return queue_.empty() && !busy_; });
  }
  if (backend_) backend_->Flush();
}

std::uint64_t AsyncBackend::DroppedCount() const noexcept {
  return dropped_.load(std::memory_order_relaxed);
}

void AsyncBackend::WorkerLoop() {
  for (;;) {
    LogRecord record;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
      if (stop_ && queue_.empty()) return;
      record = std::move(queue_.front());
      queue_.pop_front();
      busy_ = true;
    }
    if (backend_) backend_->Write(record);
    {
      std::lock_guard<std::mutex> lock(mutex_);
      busy_ = false;
      if (queue_.empty()) flushed_cv_.notify_all();
    }
  }
}

}  // namespace mgkl::logkit
