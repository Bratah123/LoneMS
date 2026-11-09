#ifndef LONEMS_GAME_SKILL_RESISTANCE_WILD_HUNTER_WILD_HUNTER_H_
#define LONEMS_GAME_SKILL_RESISTANCE_WILD_HUNTER_WILD_HUNTER_H_

#include <cstdint>
#include <optional>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::character {
struct WildHunterInfo;
}  // namespace lonems::game::character

namespace lonems::game::skill {

struct SkillUseRequest;

// GW_WildHunterInfo::GetRidingSkill 0x102D0F0: 33001006 + type, 0 for none
[[nodiscard]] int32_t GetRidingSkill(const character::WildHunterInfo& info);
// GW_WildHunterInfo::GetRidingItem 0x1530D20 (dword_1BEBE28), 0 for none
[[nodiscard]] int32_t GetRidingItem(const character::WildHunterInfo& info);
// is_jaguar_skill 0xC6E940
[[nodiscard]] bool IsJaguarSkill(int32_t skill_id);
// CUser::IsJaguarSummoned 0xC142E0: JaguarSummoned n != 0
[[nodiscard]] bool IsJaguarSummoned(const user::User& user);
// CAvatar::IsRidingWildHunterJaguar 0x4A1BB0 on the RideVehicle value
[[nodiscard]] bool IsRidingWildHunterJaguar(const user::User& user);
// QuestEx 23008 key type is set, or the type is the riding type
[[nodiscard]] bool OwnsJaguar(const user::User& user, uint8_t riding_type);
// JaguarCount 375 from QuestEx 23008, or its reset when none is owned
void SyncJaguarCount(user::User& user);
// LP 191 with the stored GW_WildHunterInfo
void SendWildHunterInfo(const user::User& user);
// CP 622 from CUIJaguarManagement::OnButtonSelect 0x102E020, UI indices
void OnJaguarChangeRequest(user::User& user, int32_t from, int32_t to);
// Owns the jaguar of the type, as a capture of it does. False out of range
bool GiveJaguar(user::User& user, uint8_t riding_type);
// Ends the LP 720 skill window and the LP 723 bonus attack the jaguar left
void ClearJaguarTickets(user::User& user);
// get_cooltime_checkskill 0xD03720: 33121255 shares 33121155's cooltime
void ShareRampageCooltime(user::User& user, int32_t used_skill_id);
// HAU 33111013 and Drill Salvo 33121016: the point near the user, room left
[[nodiscard]] std::optional<std::string_view> CheckHuntingAreaCast(
    const user::User& user, const wz::SkillEntry& skill,
    const SkillUseRequest& request);
// Replaces the user's earlier area of the skill, flipped by the sent facing
void PlaceHuntingArea(user::User& user, const wz::SkillEntry& skill,
                      int32_t level, const SkillUseRequest& request);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_RESISTANCE_WILD_HUNTER_WILD_HUNTER_H_
