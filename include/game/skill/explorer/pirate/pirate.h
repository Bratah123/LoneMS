#ifndef LONEMS_GAME_SKILL_EXPLORER_PIRATE_PIRATE_H_
#define LONEMS_GAME_SKILL_EXPLORER_PIRATE_PIRATE_H_

#include <cstdint>

#include "game/combat/combat.h"
#include "game/skill/skill_id.h"
#include "net/packets/user/user_packet.h"
#include "wz/skill_info.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// UserEffect type 5 to the user, then to the others in its field
void ShowSkillAffected(user::User& user, int32_t skill_id, int32_t level);
void ShowSkillAffectedSelect(
    user::User& user, const net::packets::user::SkillAffectedSelect& effect);

// PartyBooster is the two-state slot GetAttackSpeedDegree adds to a booster
void ApplySpeedInfusion(user::User& user, const wz::SkillEntry& skill,
                        int32_t level);

// One die, or two when second is above 0 (Double Down)
struct DiceRoll {
  int32_t first = 0;
  int32_t second = 0;
};

// How many dice a cast throws, which picks the level data's weight keys
enum class DiceCount : uint8_t { kOne, kTwo };

// A face 1-6 by the level data's weights, 4-6 when the enhance prop passes
[[nodiscard]] int32_t RollDiceFace(const field::Field& field,
                                   const wz::SkillLevelData& data,
                                   DiceCount dice, int32_t enhance_prop);

// Dice with its DiceInfo, then each face as UserEffect type 5 to all
void CastDice(user::User& user, const wz::SkillEntry& skill, int32_t level,
              const DiceRoll& roll);

// A Double Down's three hypers, which no client code reads
struct DoubleDownHypers {
  SkillId saving_grace;
  SkillId addition;
  SkillId enhance;
};

// Its text: two dice, equal on prop, the hypers as their texts say
void CastDoubleDown(user::User& user, const wz::SkillEntry& skill,
                    int32_t level, const DoubleDownHypers& hypers);
// The Cannoneer's, which has no hypers
void CastDoubleDown(user::User& user, const wz::SkillEntry& skill,
                    int32_t level);

// Whaler's Potion's text: max HP x%, ASR y, resistance v, damage taken -w%
void SetWhalerPotion(user::User& user, const wz::SkillEntry& skill,
                     int32_t level);

// Stun on hcProp for hcTime s, the keys the skill's String.wz text names
void StunHitMobsOnHcProp(const user::User& user,
                         const combat::AttackResult& result, int32_t skill_id,
                         const wz::SkillLevelData& data);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_PIRATE_PIRATE_H_
