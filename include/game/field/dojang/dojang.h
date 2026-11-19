#ifndef LONEMS_GAME_FIELD_DOJANG_DOJANG_H_
#define LONEMS_GAME_FIELD_DOJANG_DOJANG_H_

#include <cstdint>
#include <optional>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class FieldManager;

enum class DojangMode : uint8_t { kNormal, kHard, kRanked };

[[nodiscard]] std::optional<DojangMode> ParseDojangMode(std::string_view name);
[[nodiscard]] std::string_view DojangModeName(DojangMode mode);
[[nodiscard]] std::optional<DojangMode> GetDojangMode(const user::User& user);
[[nodiscard]] int32_t DojangEntriesLeft(const user::User& user,
                                        DojangMode mode);
[[nodiscard]] std::optional<std::string_view> CheckDojangEntry(
    const user::User& user, DojangMode mode, bool tester = false);
[[nodiscard]] std::optional<std::string_view> EnterDojang(FieldManager& manager,
                                                          user::User& user,
                                                          DojangMode mode,
                                                          bool tester = false);
void LeaveDojang(user::User& user);
[[nodiscard]] bool CanAdvanceDojang(const user::User& user);
[[nodiscard]] bool DojangUp(user::User& user);
[[nodiscard]] bool DojangNextFloor(user::User& user);
[[nodiscard]] bool SetDojangFloor(user::User& user, int32_t floor);
[[nodiscard]] bool ClearDojangFloor(user::User& user);
[[nodiscard]] bool SetDojangEnergy(user::User& user, int32_t value);
bool AddDojangBossEnergy(user::User& user, uint32_t mob_id, int32_t amount);
[[nodiscard]] bool CanUseDojangArt(const user::User& user, bool bamboo);
bool SpendDojangEnergy(user::User& user, bool bamboo);
void CountDojangBonusItem(user::User& user, uint32_t source_id);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_DOJANG_DOJANG_H_
