#include <algorithm>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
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
struct RecordedRecord {
  Level level;
  std::string file;
  std::uint32_t line_number;
  std::string function_name;
  std::string message;
};

struct Recorder {
  mutable std::mutex mutex;
  std::vector<RecordedRecord> records;
  int flush_count = 0;

  std::vector<RecordedRecord> Records() const {
    std::lock_guard<std::mutex> lock(mutex);
    return records;
  }

  std::vector<std::string> Messages() const {
    std::lock_guard<std::mutex> lock(mutex);
    std::vector<std::string> messages;
    messages.reserve(records.size());
    std::transform(records.begin(), records.end(), std::back_inserter(messages),
                   [](const RecordedRecord& record) { return record.message; });
    return messages;
  }

  int FlushCount() const {
    std::lock_guard<std::mutex> lock(mutex);
    return flush_count;
  }
};

class RecordingBackend final : public LoggerBackend {
 public:
  explicit RecordingBackend(std::shared_ptr<Recorder> recorder)
      : recorder_(std::move(recorder)) {}

  void Write(Level level, const char* file, std::uint32_t line_number,
             const char* function_name, const std::string& message) override {
    std::lock_guard<std::mutex> lock(recorder_->mutex);
    recorder_->records.push_back(
        RecordedRecord{level, file != nullptr ? file : "", line_number,
                       function_name != nullptr ? function_name : "", message});
  }

  void Flush() override {
    std::lock_guard<std::mutex> lock(recorder_->mutex);
    ++recorder_->flush_count;
  }

 private:
  std::shared_ptr<Recorder> recorder_;
};

void Install(Level level, const std::shared_ptr<Recorder>& recorder) {
  Logger::Shutdown();
  mgkl::logkit::detail::InstallLogger(
      level, std::make_unique<RecordingBackend>(recorder));
}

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
  auto recorder = std::make_shared<Recorder>();
  Install(Level::kWarn, recorder);

  LOG_TRACE("trace {}", 1);
  LOG_DEBUG("debug {}", 2);
  LOG_INFO("info {}", 3);
  LOG_WARN("warn {}", 4);
  LOG_ERROR("error {}", 5);

  const std::vector<RecordedRecord> records = recorder->Records();
  MGKL_LOGKIT_TEST_CHECK(records.size() == 2);
  if (records.size() != 2) return;

  MGKL_LOGKIT_TEST_CHECK(records[0].level == Level::kWarn);
  MGKL_LOGKIT_TEST_CHECK(records[0].message == "warn 4");
  MGKL_LOGKIT_TEST_CHECK(records[0].line_number > 0);
  MGKL_LOGKIT_TEST_CHECK(std::string_view(records[0].function_name)
                             .find("TestFilteringAndFields") !=
                         std::string_view::npos);
  MGKL_LOGKIT_TEST_CHECK(records[1].level == Level::kError);
  MGKL_LOGKIT_TEST_CHECK(records[1].message == "error 5");
  Logger::Shutdown();
}

void TestLazyEvaluation() {
  auto recorder = std::make_shared<Recorder>();
  Install(Level::kInfo, recorder);

  int evaluations = 0;
  LOG_DEBUG("value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  LOG_INFO("value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 1);
  const std::vector<std::string> messages = recorder->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "value=1");
  }
  Logger::Shutdown();
}

void TestDisabledState() {
  Logger::Shutdown();
  MGKL_LOGKIT_TEST_CHECK(!Logger::ShouldLog(Level::kError));
  MGKL_LOGKIT_TEST_CHECK(Logger::GetLevel() == Level::kOff);

  int evaluations = 0;
  LOG_ERROR("value={}", NextValue(&evaluations));
  MGKL_LOGKIT_TEST_CHECK(evaluations == 0);

  Logger::SetLevel(Level::kTrace);
  MGKL_LOGKIT_TEST_CHECK(Logger::GetLevel() == Level::kOff);
  Logger::Flush();
  Logger::Shutdown();
}

void TestLevelControl() {
  auto recorder = std::make_shared<Recorder>();
  Install(Level::kError, recorder);

  LOG_WARN("warn");
  Logger::SetLevel(Level::kDebug);
  MGKL_LOGKIT_TEST_CHECK(Logger::GetLevel() == Level::kDebug);
  LOG_DEBUG("debug");

  const std::vector<std::string> messages = recorder->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "debug");
  }
  Logger::Shutdown();
}

void TestFlushAndShutdown() {
  auto recorder = std::make_shared<Recorder>();
  Install(Level::kInfo, recorder);

  LOG_INFO("before");
  Logger::Flush();
  MGKL_LOGKIT_TEST_CHECK(recorder->FlushCount() >= 1);

  Logger::Shutdown();
  MGKL_LOGKIT_TEST_CHECK(!Logger::ShouldLog(Level::kError));
  LOG_ERROR("after");
  MGKL_LOGKIT_TEST_CHECK(recorder->Messages().size() == 1);
  Logger::Shutdown();
}

void TestInstallReplacesLogger() {
  auto first_recorder = std::make_shared<Recorder>();
  Install(Level::kInfo, first_recorder);
  LOG_INFO("first");

  auto second_recorder = std::make_shared<Recorder>();
  MGKL_LOGKIT_TEST_CHECK(mgkl::logkit::detail::InstallLogger(
      Level::kInfo, std::make_unique<RecordingBackend>(second_recorder)));
  MGKL_LOGKIT_TEST_CHECK(first_recorder->FlushCount() >= 1);

  LOG_INFO("second");
  MGKL_LOGKIT_TEST_CHECK(first_recorder->Messages().size() == 1);
  const std::vector<std::string> messages = second_recorder->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "second");
  }
  Logger::Shutdown();
}

void TestConcurrentLogging() {
  auto recorder = std::make_shared<Recorder>();
  Install(Level::kInfo, recorder);
  constexpr int kThreads = 4;
  constexpr int kPerThread = 200;

  std::vector<std::thread> threads;
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back([t] {
      for (int i = 0; i < kPerThread; ++i) {
        LOG_INFO("thread {} iter {}", t, i);
      }
    });
  }
  for (std::thread& thread : threads) thread.join();

  MGKL_LOGKIT_TEST_CHECK(recorder->Records().size() == kThreads * kPerThread);
  Logger::Shutdown();
}

}  // namespace

int main() {
  TestLevelToStr();
  TestFilteringAndFields();
  TestLazyEvaluation();
  TestDisabledState();
  TestLevelControl();
  TestFlushAndShutdown();
  TestInstallReplacesLogger();
  TestConcurrentLogging();

  std::cout << State().checks << " checks, " << State().failures
            << " failures\n";
  return State().failures == 0 ? 0 : 1;
}
