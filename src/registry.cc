#include "mgkl/logkit/log.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "internal/adapter_registry.h"
#include "internal/backend.h"
#include "internal/default_logger.h"

namespace mgkl::logkit {
namespace {

struct AdapterState {
  AdapterState() {
    adapters.emplace("default", CreateDefaultLogger);
  }

  std::mutex mutex;
  std::unordered_map<std::string, AdapterFactory> adapters;
};

AdapterState& Adapters() {
  static AdapterState state;
  return state;
}

struct RegistryState {
  std::mutex mutex;
  std::unordered_map<std::string, Logger> loggers;
  Logger default_logger;
  bool default_initialized = false;
  bool shutdown = false;
};

RegistryState& State() {
  static RegistryState state;
  return state;
}

void FlushOld(const std::shared_ptr<LogBackend>& backend) {
  if (backend) backend->Flush();
}

}  // namespace

namespace detail {

void RegisterAdapterFactory(std::string name, AdapterFactory factory) {
  if (!factory) return;
  AdapterState& state = Adapters();
  std::lock_guard<std::mutex> lock(state.mutex);
  state.adapters[std::move(name)] = std::move(factory);
}

std::optional<Logger> CreateAdapterLogger(const Config& config) {
  AdapterFactory factory;
  {
    AdapterState& state = Adapters();
    std::lock_guard<std::mutex> lock(state.mutex);
    auto it = state.adapters.find(config.adapter);
    if (it == state.adapters.end()) return std::nullopt;
    factory = it->second;
  }
  return factory(config);
}

}  // namespace detail

void LoggerRegistry::RegisterAdapter(std::string name,
                                     AdapterFactory factory) {
  detail::RegisterAdapterFactory(std::move(name), std::move(factory));
}

void LoggerRegistry::Register(std::string name, Logger logger) {
  RegistryState& state = State();
  Logger existing;
  bool found = false;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    auto it = state.loggers.find(name);
    if (it != state.loggers.end()) {
      existing = it->second;
      found = true;
    } else {
      if (!detail::LoggerAccess::HasState(logger)) {
        logger = Logger();
      }
      state.loggers.emplace(std::move(name), std::move(logger));
    }
  }
  if (!found) return;
  FlushOld(detail::LoggerAccess::Reset(existing, logger));
}

Logger LoggerRegistry::Get(std::string_view name) {
  RegistryState& state = State();
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    auto it = state.loggers.find(std::string(name));
    if (it != state.loggers.end()) return it->second;
  }
  return Default();
}

void LoggerRegistry::SetDefault(Logger logger) {
  RegistryState& state = State();
  Logger target;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    state.default_initialized = true;
    target = state.default_logger;
  }
  FlushOld(detail::LoggerAccess::Reset(target, logger));
}

Logger LoggerRegistry::Default() {
  RegistryState& state = State();
  Logger result;
  std::shared_ptr<LogBackend> old;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    if (!state.default_initialized && !state.shutdown) {
      state.default_initialized = true;
      Logger created;
      created.Init(Config{});
      old = detail::LoggerAccess::Reset(state.default_logger, created);
    }
    result = state.default_logger;
  }
  FlushOld(old);
  return result;
}

void LoggerRegistry::FlushAll() {
  RegistryState& state = State();
  std::vector<Logger> snapshot;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    snapshot.reserve(state.loggers.size() + 1);
    snapshot.push_back(state.default_logger);
    std::transform(
        state.loggers.begin(), state.loggers.end(),
        std::back_inserter(snapshot),
        [](const auto& entry) { return entry.second; });
  }
  for (const Logger& logger : snapshot) logger.Flush();
}

void LoggerRegistry::Shutdown() {
  RegistryState& state = State();
  std::vector<Logger> snapshot;
  {
    std::lock_guard<std::mutex> lock(state.mutex);
    state.shutdown = true;
    state.default_initialized = true;
    snapshot.reserve(state.loggers.size() + 1);
    snapshot.push_back(state.default_logger);
    std::transform(
        state.loggers.begin(), state.loggers.end(),
        std::back_inserter(snapshot),
        [](const auto& entry) { return entry.second; });
    state.loggers.clear();
  }
  for (Logger& logger : snapshot) logger.Shutdown();
}

}  // namespace mgkl::logkit
