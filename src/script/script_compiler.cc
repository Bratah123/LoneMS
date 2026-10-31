#include "script/script_compiler.h"

#include <Luau/Ast.h>
#include <Luau/BytecodeBuilder.h>
#include <Luau/Compiler.h>
#include <Luau/ParseResult.h>
#include <Luau/Parser.h>

#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <string_view>

namespace lonems::script {

namespace {

constexpr int kOptimizationLevel = 2;
constexpr int kDebugLevel = 1;
constexpr uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

}  // namespace

// Luau::compile marks a failed compile with a leading zero byte
std::expected<std::string, std::string> CompileScript(
    const std::string_view source) {
  Luau::CompileOptions options;
  options.optimizationLevel = kOptimizationLevel;
  options.debugLevel = kDebugLevel;

  Luau::Allocator allocator;
  Luau::AstNameTable names(allocator);
  const Luau::ParseResult parsed =
      Luau::Parser::parse(source.data(), source.size(), names, allocator);
  if (!parsed.errors.empty()) {
    const Luau::ParseError& err = parsed.errors.front();
    return std::unexpected(
        std::format(":{}: {}", err.getLocation().begin.line + 1, err.what()));
  }

  std::string bytecode;
  try {
    Luau::BytecodeBuilder builder;
    Luau::compileOrThrow(builder, parsed, names, options);
    bytecode = builder.getBytecode();
  } catch (const Luau::CompileError& err) {
    return std::unexpected(
        std::format(":{}: {}", err.getLocation().begin.line + 1, err.what()));
  }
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
