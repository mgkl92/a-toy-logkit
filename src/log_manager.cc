#include "mgkl/logkit/log_manager.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "mgkl/logkit/default_logger.h"

namespace mgkl::logkit {
namespace {

struct Registry {
  std::mutex mutex;
  std::atomic<std::shared_ptr<const Logger>> default_logger;
  std::unordered_map<std::string, Logger> named_loggers;
};

Registry& GetRegistry() {
  static Registry registry;
  return registry;
}

// Requires |registry.mutex| to be held.
Logger EnsureDefaultLocked(Registry& registry) {
  std::shared_ptr<const Logger> current =
      registry.default_logger.load(std::memory_order_relaxed);
  if (!current) {
    current = std::make_shared<const Logger>(
        CreateDefaultLogger(LoggerConfig{}));
    registry.default_logger.store(current, std::memory_order_release);
  }
  return *current;
}

}  // namespace

Logger LogManager::Default() {
  Registry& registry = GetRegistry();
  std::shared_ptr<const Logger> current =
      registry.default_logger.load(std::memory_order_acquire);
  if (current) return *current;

  std::lock_guard<std::mutex> lock(registry.mutex);
  return EnsureDefaultLocked(registry);
}

void LogManager::SetDefault(Logger logger) {
  Registry& registry = GetRegistry();
  std::shared_ptr<const Logger> stored =
      std::make_shared<const Logger>(std::move(logger));
  std::lock_guard<std::mutex> lock(registry.mutex);
  registry.default_logger.store(std::move(stored), std::memory_order_release);
  registry.named_loggers.clear();
}

Logger LogManager::Get(std::string_view name) {
  Registry& registry = GetRegistry();
  std::lock_guard<std::mutex> lock(registry.mutex);
  Logger base = EnsureDefaultLocked(registry);
  std::string key(name);
  auto it = registry.named_loggers.find(key);
  if (it != registry.named_loggers.end()) return it->second;
  Logger logger = base.Derive(key);
  registry.named_loggers.emplace(std::move(key), logger);
  return logger;
}

void LogManager::Shutdown() {
  std::vector<Logger> loggers;
  {
    Registry& registry = GetRegistry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    std::shared_ptr<const Logger> current =
        registry.default_logger.load(std::memory_order_relaxed);
    if (current) {
      loggers.push_back(*current);
      registry.default_logger.store(std::shared_ptr<const Logger>(),
                                    std::memory_order_release);
    }
    for (const auto& entry : registry.named_loggers) {
      loggers.push_back(entry.second);
    }
    registry.named_loggers.clear();
  }
  for (const Logger& logger : loggers) logger.Flush();
}

}  // namespace mgkl::logkit
