#ifndef LONEMS_SCRIPT_SCRIPT_RESOLVER_H_
#define LONEMS_SCRIPT_SCRIPT_RESOLVER_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace lonems::wz {
class NpcTemplate;
}  // namespace lonems::wz

namespace lonems::script {

[[nodiscard]] int32_t ScriptDate(std::chrono::system_clock::time_point now);

[[nodiscard]] std::vector<std::string> NpcScriptNames(
    int32_t template_id, const wz::NpcTemplate* npc, int32_t today);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_RESOLVER_H_
