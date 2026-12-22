#ifndef MGKL_LOGKIT_INTERNAL_ADAPTER_REGISTRY_H_
#define MGKL_LOGKIT_INTERNAL_ADAPTER_REGISTRY_H_

#include <optional>
#include <string>

#include "internal/backend.h"

namespace mgkl::logkit::detail {

void RegisterAdapterFactory(std::string name, AdapterFactory factory);
std::optional<Logger> CreateAdapterLogger(const Config& config);

}  // namespace mgkl::logkit::detail

#endif  // MGKL_LOGKIT_INTERNAL_ADAPTER_REGISTRY_H_
