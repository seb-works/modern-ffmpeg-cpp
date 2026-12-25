#pragma once

namespace mff::domain {

// Single source of truth for runtime version strings (checked against CMakeLists.txt by scripts/check-docs.mjs)
inline constexpr const char* kVersion = "0.3.0";

}  // namespace mff::domain
