#include "mgkl/logkit/backend/default_backend.h"
#include "mgkl/logkit/logkit.h"

int main() {
  mgkl::logkit::DefaultConfig cfg;
  cfg.level = mgkl::logkit::Level::kDebug;
  cfg.file = "mgkl_logkit_example.log";

  if (!mgkl::logkit::Logger::Init(cfg)) return 1;

  LOG_INFO("server started on port {}", 8080);
  LOG_DEBUG("connected: {}", "127.0.0.1");
  LOG_WARN("slow request: {} ms", 120);

  mgkl::logkit::Logger::Flush();
  mgkl::logkit::Logger::Shutdown();
  return 0;
}
