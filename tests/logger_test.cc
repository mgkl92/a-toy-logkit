#include <algorithm>
#include <chrono>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "internal/backend.h"
#include "mgkl/logkit/logkit.h"

namespace {

using mgkl::logkit::Level;
using mgkl::logkit::LevelToStr;
using mgkl::logkit::Logger;
using mgkl::logkit::LoggerBackend;
using mgkl::logkit::LoggerFactory;
using mgkl::logkit::LogRecord;
using mgkl::logkit::detail::LoggerAccess;

struct TestState {
  int checks = 0;
  int failures = 0;
};

TestState& State() {
  static TestState state;
  return state;
}

#define MGKL_LOGKIT_TEST_CHECK(condition)                    \
  do {                                                       \
    ++State().checks;                                        \
    if (!(condition)) {                                      \
      ++State().failures;                                    \
      std::cerr << __FILE__ << ":" << __LINE__               \
                << ": check failed: " << #condition << "\n"; \
    }                                                        \
  } while (0)

class RecordingBackend final : public LoggerBackend {
 public:
  void Write(const LogRecord& record) override {
    std::lock_guard<std::mutex> lock(mutex_);
    records_.push_back(record);
  }

  void Flush() override {
    std::lock_guard<std::mutex> lock(mutex_);
    ++flush_count_;
  }

  std::vector<LogRecord> Records() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return records_;
  }

  std::vector<std::string> Messages() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> messages;
    messages.reserve(records_.size());
    std::transform(records_.begin(), records_.end(),
                   std::back_inserter(messages),
                   [](const LogRecord& record) { return record.message; });
    return messages;
  }

  int FlushCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return flush_count_;
  }

 private:
  mutable std::mutex mutex_;
  std::vector<LogRecord> records_;
  int flush_count_ = 0;
};

int NextValue(int* counter) {
  ++(*counter);
  return *counter;
}

void TestLevelToStr() {
  MGKL_LOGKIT_TEST_CHECK(std::string_view(LevelToStr(Level::kInfo)) == "INFO");
  MGKL_LOGKIT_TEST_CHECK(std::string_view(LevelToStr(Level::kCritical)) ==
                         "CRITICAL");
}

void TestFilteringAndFields() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kWarn, backend);

  LOG_TRACE(logger, "trace {}", 1);
  LOG_DEBUG(logger, "debug {}", 2);
  LOG_INFO(logger, "info {}", 3);
  LOG_WARN(logger, "warn {}", 4);
  LOG_ERROR(logger, "error {}", 5);

  const std::vector<LogRecord> records = backend->Records();
  MGKL_LOGKIT_TEST_CHECK(records.size() == 2);
  if (records.size() != 2) return;

  MGKL_LOGKIT_TEST_CHECK(records[0].level == Level::kWarn);
  MGKL_LOGKIT_TEST_CHECK(records[0].message == "warn 4");
  MGKL_LOGKIT_TEST_CHECK(records[0].location.line > 0);
  MGKL_LOGKIT_TEST_CHECK(std::string_view(records[0].location.function)
                             .find("TestFilteringAndFields") !=
                         std::string_view::npos);
  MGKL_LOGKIT_TEST_CHECK(records[0].thread_id == std::this_thread::get_id());
  MGKL_LOGKIT_TEST_CHECK(records[0].timestamp.time_since_epoch().count() > 0);
  MGKL_LOGKIT_TEST_CHECK(records[1].level == Level::kError);
  MGKL_LOGKIT_TEST_CHECK(records[1].message == "error 5");
}

void TestLazyEvaluation() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kInfo, backend);

  int evaluations = 0;
  LOG_DEBUG(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  LOG_INFO(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 1);
  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "value=1");
  }
}

void TestNullLogger() {
  Logger logger;
  MGKL_LOGKIT_TEST_CHECK(!logger);
  MGKL_LOGKIT_TEST_CHECK(!logger.ShouldLog(Level::kError));
  MGKL_LOGKIT_TEST_CHECK(logger.GetLevel() == Level::kOff);

  int evaluations = 0;
  LOG_ERROR(logger, "value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  logger.SetLevel(Level::kTrace);
  MGKL_LOGKIT_TEST_CHECK(logger.GetLevel() == Level::kOff);
  logger.Flush();
  logger.Close();
}

void TestSetLevel() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kError, backend);

  LOG_WARN(logger, "warn");
  logger.SetLevel(Level::kDebug);
  LOG_DEBUG(logger, "debug");

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "debug");
  }
}

void TestLevelMethods() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kTrace, backend);

  logger.Trace("trace {}", 1);
  logger.Debug("debug {}", 2);
  logger.Info("info {}", 3);
  logger.Warn("warn {}", 4);
  logger.Error("error {}", 5);
  logger.Critical("critical {}", 6);

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 6);
  if (messages.size() == 6) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "trace 1");
    MGKL_LOGKIT_TEST_CHECK(messages[1] == "debug 2");
    MGKL_LOGKIT_TEST_CHECK(messages[2] == "info 3");
    MGKL_LOGKIT_TEST_CHECK(messages[3] == "warn 4");
    MGKL_LOGKIT_TEST_CHECK(messages[4] == "error 5");
    MGKL_LOGKIT_TEST_CHECK(messages[5] == "critical 6");
  }
}

void TestConcurrentLogging() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger = LoggerAccess::Make(Level::kInfo, backend);
  constexpr int kThreads = 4;
  constexpr int kPerThread = 200;

  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([logger, t]() mutable {
      for (int i = 0; i < kPerThread; ++i) {
        LOG_INFO(logger, "thread {} iter {}", t, i);
      }
    });
  }
  for (std::thread& thread : threads) thread.join();

  MGKL_LOGKIT_TEST_CHECK(backend->Records().size() == kThreads * kPerThread);
}

struct TestConfig {
  Level level = Level::kInfo;
  std::shared_ptr<RecordingBackend> backend;
};

}  // namespace

namespace mgkl::logkit {

template <>
struct LoggerFactory<TestConfig> {
  static std::optional<Logger> Create(const TestConfig& config) noexcept {
    if (!config.backend) return std::nullopt;
    return detail::LoggerAccess::Make(config.level, config.backend);
  }
};

}  // namespace mgkl::logkit

namespace {

void TestFactoryCreateAndFailure() {
  auto backend = std::make_shared<RecordingBackend>();
  TestConfig config;
  config.level = Level::kDebug;
  config.backend = backend;

  auto logger = LoggerFactory<TestConfig>::Create(config);
  MGKL_LOGKIT_TEST_CHECK(logger.has_value());
  if (logger) {
    MGKL_LOGKIT_TEST_CHECK(static_cast<bool>(*logger));
    LOG_DEBUG(*logger, "created {}", 1);
  }

  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "created 1");
  }

  TestConfig invalid;
  auto failed = LoggerFactory<TestConfig>::Create(invalid);
  MGKL_LOGKIT_TEST_CHECK(!failed.has_value());
}

void TestAliasesAndClose() {
  auto backend = std::make_shared<RecordingBackend>();
  TestConfig config;
  config.level = Level::kInfo;
  config.backend = backend;
  auto logger = LoggerFactory<TestConfig>::Create(config);
  MGKL_LOGKIT_TEST_CHECK(logger.has_value());
  if (!logger) return;

  Logger copy = *logger;
  LOG_INFO(copy, "one");
  copy.SetLevel(Level::kError);
  MGKL_LOGKIT_TEST_CHECK(logger->GetLevel() == Level::kError);

  LOG_WARN(*logger, "filtered");
  LOG_ERROR(*logger, "two");

  logger->Flush();
  MGKL_LOGKIT_TEST_CHECK(backend->FlushCount() == 1);

  logger->Close();
  MGKL_LOGKIT_TEST_CHECK(!copy);
  MGKL_LOGKIT_TEST_CHECK(!*logger);
  MGKL_LOGKIT_TEST_CHECK(backend->FlushCount() == 2);

  LOG_ERROR(copy, "after close");
  logger->Close();
  MGKL_LOGKIT_TEST_CHECK(backend->Messages().size() == 2);
}

}  // namespace

int main() {
  TestLevelToStr();
  TestFilteringAndFields();
  TestLazyEvaluation();
  TestNullLogger();
  TestSetLevel();
  TestLevelMethods();
  TestConcurrentLogging();
  TestFactoryCreateAndFailure();
  TestAliasesAndClose();

  std::cout << State().checks << " checks, " << State().failures
            << " failures\n";
  return State().failures == 0 ? 0 : 1;
}
