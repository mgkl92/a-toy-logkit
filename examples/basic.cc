#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::Config config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "mgkl_logkit_example.log";

  mgkl::logkit::LoggerRegistry::Register(
      "app", mgkl::logkit::CreateDefaultLogger(config));
  mgkl::logkit::LoggerRegistry::SetDefault(
      mgkl::logkit::LoggerRegistry::Get("app"));

  MGKL_LOGKIT_INFO("server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG("connected: {}", "127.0.0.1");
  MGKL_LOGKIT_WARN("slow request: {} ms", 120);

  mgkl::logkit::LoggerRegistry::FlushAll();
  mgkl::logkit::LoggerRegistry::Shutdown();
  return 0;
}
