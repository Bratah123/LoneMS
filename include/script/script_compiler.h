#ifndef LONEMS_SCRIPT_SCRIPT_COMPILER_H_
#define LONEMS_SCRIPT_SCRIPT_COMPILER_H_

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace lonems::script {

[[nodiscard]] std::expected<std::string, std::string> CompileScript(
    std::string_view source);

[[nodiscard]] uint64_t HashSource(std::string_view source);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_COMPILER_H_
