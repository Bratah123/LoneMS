#ifndef LONEMS_GAME_SKILL_PARTY_AURA_H_
#define LONEMS_GAME_SKILL_PARTY_AURA_H_

#include <cstddef>
#include <cstdint>

#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class AffectedAreaPool;
class UserPool;
}  // namespace lonems::game::field

namespace lonems::game::skill {

[[nodiscard]] bool IsPartyAreaBuff(int32_t skill_id);
void SyncPartyAreaBuffs(const field::AffectedAreaPool& pool,
                        const field::UserPool& users,
                        stat::TemporaryStatClock::time_point now);
void ClearPartyAreaBuffs(user::User& user);

// A stat its caster holds and lends to the party members inside its rect
struct PartyAuraSpec {
  stat::CharacterTemporaryStat stat{};
  // The extra that tells the caster's entry from a member's copy
  size_t mode_extra = 0;
  // The extra of a copy that holds its caster's character id
  size_t caster_extra = 0;
  int32_t caster_value = 0;
  int32_t member_value = 0;
};

// Gives the member its copy of the aura the caster holds
using PartyAuraApply = void (*)(user::User& member, const user::User& caster);

// The user's own entry of the aura, nullptr for none or a copy
[[nodiscard]] const stat::TemporaryStatEntry* FindCasterAura(
    const user::User& user, const PartyAuraSpec& spec);
// The copy of another caster's aura the user holds, nullptr for none
[[nodiscard]] const stat::TemporaryStatEntry* FindMemberAura(
    const user::User& user, const PartyAuraSpec& spec);
// Both alive in one field, each in the other's party, inside the level rect
[[nodiscard]] bool IsInPartyAura(const user::User& caster,
                                 const user::User& member,
                                 const wz::SkillLevelData& data);
// Each party member in the rect that holds no entry of the stat gets a copy
void SyncPartyAuraMembers(const user::User& caster, const PartyAuraSpec& spec,
                          const wz::SkillLevelData& data, PartyAuraApply apply);
// The caster of the member's copy while it still casts that reason, or nullptr
[[nodiscard]] const user::User* FindPartyAuraCaster(const user::User& member,
                                                    const PartyAuraSpec& spec);
// Ends every copy of the caster's reason its party holds in the field
void EndPartyAuraCopies(const user::User& caster, const PartyAuraSpec& spec,
                        int32_t reason);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_PARTY_AURA_H_
