#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"
#include "mgkl/logkit/log_manager.h"

int main() {
  mgkl::logkit::LoggerConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "mgkl_logkit_example.log";

  mgkl::logkit::LogManager::SetDefault(
      mgkl::logkit::CreateDefaultLogger(config));

  MGKL_LOGKIT_INFO("server started on port {}", 8080);

  mgkl::logkit::Logger http = mgkl::logkit::LogManager::Get("net.http");
  MGKL_LOGKIT_DEBUG_TO(http, "connected: {}", "127.0.0.1");
  MGKL_LOGKIT_WARN_TO(http, "slow request: {} ms", 120);

  mgkl::logkit::LogManager::Shutdown();
  return 0;
}
