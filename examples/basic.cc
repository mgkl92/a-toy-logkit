#include "mgkl/logkit/backend/default_backend.h"
#include "mgkl/logkit/logkit.h"

int main() {
  mgkl::logkit::DefaultConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "mgkl_logkit_example.log";

  auto logger =
      mgkl::logkit::LoggerFactory<mgkl::logkit::DefaultConfig>::Create(config);
  if (!logger) return 1;

  LOG_INFO(*logger, "server started on port {}", 8080);
  LOG_DEBUG(*logger, "connected: {}", "127.0.0.1");
  LOG_WARN(*logger, "slow request: {} ms", 120);

  logger->Flush();
  logger->Close();
  return 0;
}
