#include "script/script_compiler.h"

#include <Luau/Compiler.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace lonems::script {

namespace {

constexpr int kOptimizationLevel = 1;
constexpr int kDebugLevel = 1;
constexpr uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

}  // namespace

// Luau::compile marks a failed compile with a leading zero byte.
std::expected<std::string, std::string> CompileScript(
    const std::string_view source) {
  Luau::CompileOptions options;
  options.optimizationLevel = kOptimizationLevel;
  options.debugLevel = kDebugLevel;
  std::string bytecode = Luau::compile(std::string(source), options);
  if (bytecode.empty()) {
    return std::unexpected(std::string("empty compiler output"));
  }
  if (bytecode.front() == '\0') {
    return std::unexpected(bytecode.substr(1));
  }
  return bytecode;
}

uint64_t HashSource(const std::string_view source) {
  uint64_t hash = kFnvOffsetBasis;
  for (const char byte : source) {
    hash ^= static_cast<uint8_t>(byte);
    hash *= kFnvPrime;
  }
  return hash;
}

}  // namespace lonems::script
