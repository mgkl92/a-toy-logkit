#include "mgkl/logkit/log.h"

#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>

#include "internal/adapter_registry.h"
#include "internal/backend.h"

namespace mgkl::logkit {

struct Logger::State {
  std::mutex mutex;
  Level level = Level::kOff;
  std::shared_ptr<LogBackend> backend;
};

Logger::Logger() : state_(std::make_shared<State>()) {}

bool Logger::Init(const Config& config) {
  std::optional<Logger> created = detail::CreateAdapterLogger(config);
  if (!created.has_value()) return false;
  std::shared_ptr<LogBackend> old =
      detail::LoggerAccess::Reset(*this, *created);
  if (old) old->Flush();
  return true;
}

bool Logger::ShouldLog(Level level) const {
  if (!state_) return false;
  std::lock_guard<std::mutex> lock(state_->mutex);
  if (!state_->backend) return false;
  if (level == Level::kOff) return false;
  return level >= state_->level;
}

void Logger::SetLevel(Level level) {
  if (!state_) return;
  std::lock_guard<std::mutex> lock(state_->mutex);
  if (!state_->backend) return;
  state_->level = level;
}

Level Logger::GetLevel() const {
  if (!state_) return Level::kOff;
  std::lock_guard<std::mutex> lock(state_->mutex);
  if (!state_->backend) return Level::kOff;
  return state_->level;
}

void Logger::Flush() const {
  if (!state_) return;
  std::shared_ptr<LogBackend> backend;
  {
    std::lock_guard<std::mutex> lock(state_->mutex);
    backend = state_->backend;
  }
  if (backend) backend->Flush();
}

void Logger::Shutdown() {
  if (!state_) return;
  std::shared_ptr<LogBackend> old;
  {
    std::lock_guard<std::mutex> lock(state_->mutex);
    old = std::move(state_->backend);
    state_->backend.reset();
    state_->level = Level::kOff;
  }
  if (old) old->Flush();
}

Logger::operator bool() const {
  if (!state_) return false;
  std::lock_guard<std::mutex> lock(state_->mutex);
  return state_->backend != nullptr;
}

void Logger::Emit(Level level, const char* file, std::uint32_t line,
                  const char* function, std::string message) const {
  if (!state_) return;
  std::shared_ptr<LogBackend> backend;
  {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (!state_->backend || level == Level::kOff ||
        level < state_->level) {
      return;
    }
    backend = state_->backend;
  }

  LogRecord record;
  record.level = level;
  record.timestamp = std::chrono::system_clock::now();
  record.location.file = file != nullptr ? file : "";
  record.location.line = line;
  record.location.function = function != nullptr ? function : "";
  record.thread_id = std::this_thread::get_id();
  record.message = std::move(message);
  backend->Write(record);
}

namespace detail {

Logger LoggerAccess::Make(Level level,
                          std::shared_ptr<LogBackend> backend) {
  Logger logger;
  logger.state_->level = level;
  logger.state_->backend = std::move(backend);
  return logger;
}

Logger LoggerAccess::MakeDisabled(Level level) {
  return Make(level, nullptr);
}

bool LoggerAccess::HasState(const Logger& logger) {
  return logger.state_ != nullptr;
}

std::shared_ptr<LogBackend> LoggerAccess::Reset(
    Logger& target, const Logger& source) {
  if (target.state_ != nullptr && target.state_ == source.state_) {
    return nullptr;
  }
  Level level = Level::kOff;
  std::shared_ptr<LogBackend> backend;
  if (source.state_ != nullptr) {
    std::lock_guard<std::mutex> lock(source.state_->mutex);
    level = source.state_->level;
    backend = source.state_->backend;
  }
  return Reset(target, level, std::move(backend));
}

std::shared_ptr<LogBackend> LoggerAccess::Reset(
    Logger& target, Level level, std::shared_ptr<LogBackend> backend) {
  if (!target.state_) {
    target = Make(level, std::move(backend));
    return nullptr;
  }
  std::shared_ptr<LogBackend> new_backend = backend;
  std::shared_ptr<LogBackend> old;
  {
    std::lock_guard<std::mutex> lock(target.state_->mutex);
    old = std::move(target.state_->backend);
    target.state_->backend = std::move(backend);
    target.state_->level = level;
  }
  if (old == new_backend) return nullptr;
  return old;
}

}  // namespace detail

}  // namespace mgkl::logkit
