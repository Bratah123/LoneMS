#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/shade/shade.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kShockwave =
    SkillIdValue(SkillId::kHidden2GroundPoundShockwave);
// The 25100002 SkillValues slot: the steady ms of the hit that may cast it
constexpr size_t kShockwaveArmedValue = 0;
// TryDoingMeleeAttack 0x14EA8E2 sends the CP 229 right after the hit's CP 105
constexpr std::chrono::milliseconds kShockwaveCastWindow{1000};

void ArmShockwave(user::User& user) {
  std::ignore = user.skills().SetSkillValue(kShockwave, kShockwaveArmedValue,
                                            util::NowSteadyMillis());
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kHidden2GroundPound) {
  OpenShadeChain(user, request.skill_id);
  ArmShockwave(user);
}

// 25100001's type 1 addAttack loops back for free, a fresh press pays
LONEMS_ATTACK_GATE(SkillId::kHidden2GroundPound) {
  const combat::AttackGate looped = TakeShadeChain(user, request.skill_id, now);
  if (looped.result == combat::AttackGateResult::kAllowFree) {
    return looped;
  }
  return combat::AttackGate{.result = combat::AttackGateResult::kAllow,
                            .reason = {}};
}

LONEMS_ATTACK_GATE(SkillId::kHidden2GroundPound2ndHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden2GroundPound2ndHit) {
  OpenShadeChain(user, request.skill_id);
  ArmShockwave(user);
}

// The finalAttack of both hits, cast even when the hit missed
LONEMS_SKILL_USE_GATE(SkillId::kHidden2GroundPoundShockwave) {
  const int64_t armed =
      user.skills().skill_values().Get(kShockwave, kShockwaveArmedValue);
  if (armed == 0 ||
      util::NowSteadyMillis() - armed > kShockwaveCastWindow.count()) {
    return std::string_view("no accepted Ground Pound hit just before it");
  }
  return std::nullopt;
}

// x is the Speed n of each listed mob inside the level rect
LONEMS_SKILL_HANDLER(SkillId::kHidden2GroundPoundShockwave) {
  std::ignore =
      user.skills().SetSkillValue(kShockwave, kShockwaveArmedValue, 0);
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || data.time() <= 0 || data.x() >= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry slow{
      .stat = mob::MobStatFlag::kSpeed,
      .value = data.x(),
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(data.time())};
  const user::FieldPosition& caster = user.position();
  const std::span<const uint32_t> listed = request.target_mobs.list();
  for (const uint32_t mob_id : listed.first(
           std::min(listed.size(),
                    static_cast<size_t>(std::max(data.mob_count(), 0))))) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !IsInPartySkillRange(data, {.x = caster.x, .y = caster.y},
                             (caster.move_action & 1) != 0,
                             {.x = mob->x(), .y = mob->y()}) ||
        !RollSkillProp(*field, data.prop())) {
      continue;
    }
    if (const mob::MobTemporaryStatEntry* held =
            mob->GetTemporaryStat(mob::MobStatFlag::kSpeed);
        held != nullptr && held->reason != request.skill_id) {
      continue;
    }
    std::ignore = field->SetMobTemporaryStat(mob_id, std::span(&slow, 1), now);
  }
}

}  // namespace lonems::game::skill
