#include <chrono>
#include <cstdint>

#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/job/phantom_constants.h"
#include "game/field/field.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/phantom/phantom.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The cards, their follow-ups and the floor cards' dots raise no card
[[nodiscard]] bool RaisesCartes(const SkillEventData::AttackResolved& attack) {
  if (attack.request == nullptr || attack.request->area_dot) {
    return false;
  }
  switch (static_cast<SkillId>(attack.skill_id)) {
    case SkillId::kPhantom2CarteBlanche:
    case SkillId::kPhantom4CarteNoir:
    case SkillId::kPhantom3RapierWit1008:
    case SkillId::kPhantom4Penombre1010:
    case SkillId::kPhantom4RoseCarteFinale:
      return false;
    default:
      return true;
  }
}

// PDamageForPvM's main critical terms, for a target with no exact replay
[[nodiscard]] int32_t GetFallbackCriticalRate(const user::User& user) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  const int32_t rate =
      combat::kBaseCriticalRate + user.stat().passive_skill_data().cr +
      user.stat().secondary_stat().attack_item_option().critical_prob +
      temporary.GetValue(CharacterTemporaryStat::kIndieCr) +
      (temporary.GetValue(CharacterTemporaryStat::kSharpEyes) >>
       combat::kCriticalPackRateShift) +
      (temporary.GetValue(CharacterTemporaryStat::kBullsEye) >>
       combat::kCriticalPackRateShift);
  return combat::ClampRate(rate);
}

[[nodiscard]] bool IsCriticalTarget(const user::User& user,
                                    const field::Field& field,
                                    const combat::AttackTargetResult& target) {
  if (target.replayed) {
    return target.critical;
  }
  return RollSkillProp(field, GetFallbackCriticalRate(user));
}

}  // namespace

void ProcCartes(user::User& user, const wz::SkillEntry& carte,
                const int32_t level,
                const SkillEventData::AttackResolved& attack) {
  field::Field* field = user.field();
  if (level <= 0 || attack.result == nullptr || field == nullptr ||
      user.dead() || !RaisesCartes(attack)) {
    return;
  }
  const int32_t prop = carte.GetLevelData(level).prop();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int32_t deck = GetDeck(user);
  const int32_t max_deck = GetMaxDeck(user);
  int32_t cards = 0;
  // CForceAtom::Update 0x8A4178 retargets a card whose mob died
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    if (target.damage <= 0 || !IsCriticalTarget(user, *field, target) ||
        !RollSkillProp(*field, prop)) {
      continue;
    }
    IssueCarte(user, carte.skill_id(), target.mob_id,
               constants::kCarteStartDelay, now);
    ++cards;
  }
  if (cards == 0 || max_deck == 0) {
    return;
  }
  // OnIncJudgementStackResponse 0x14C4970 auto casts only on a new LP 646
  if (deck >= max_deck) {
    SendDeck(user);
    return;
  }
  AddDeck(user, cards);
}

LONEMS_SKILL_HANDLER(SkillId::kPhantom2CaneBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// Carte Noir replaces it once learned
LONEMS_SKILL_EVENT(SkillId::kPhantom2CarteBlanche,
                   SkillEvent::kAttackResolved) {
  if (GetCarteSkill(user) != skill.skill_id()) {
    return;
  }
  ProcCartes(user, skill, level, event.attack_resolved);
}

}  // namespace lonems::game::skill
