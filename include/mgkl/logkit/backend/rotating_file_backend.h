#ifndef MGKL_LOGKIT_BACKEND_ROTATING_FILE_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_ROTATING_FILE_BACKEND_H_

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>

#include "mgkl/logkit/formatter/formatter.h"
#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Size-based rotating file backend. Keeps |max_files| backup files named
// "<path>.1" ... "<path>.<max_files>". A |max_files| of 0 truncates on
// rotation. A |max_bytes| of 0 disables rotation.
//
// The file is opened lazily on the first write. If it cannot be opened, lines
// fall back to stderr instead of being silently dropped.
class RotatingFileBackend final : public LogBackend {
 public:
  RotatingFileBackend(std::filesystem::path path, std::size_t max_bytes,
                      int max_files, std::shared_ptr<Formatter> formatter);

  void Write(const LogRecord& record) override;
  void Flush() override;

 private:
  std::filesystem::path BackupPath(int index) const;
  void OpenLocked();
  void RotateLocked();

  std::filesystem::path path_;
  std::size_t max_bytes_;
  int max_files_;
  std::shared_ptr<Formatter> formatter_;
  std::ofstream file_;
  std::size_t current_size_ = 0;
  std::mutex mutex_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_ROTATING_FILE_BACKEND_H_
