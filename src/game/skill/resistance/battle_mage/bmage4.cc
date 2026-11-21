#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/job/battle_mage_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/battle_mage/battle_mage.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Its text: a prop chance to stun for time s. Not used on bosses
void StunBMageTargets(const user::User& user,
                      const combat::AttackRequest& request,
                      const wz::SkillLevelData& data,
                      const combat::AttackResult& result) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(data.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), data.prop(), false);
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kBMage4DarkAura) {
  CastBMageAura(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBMage4WeakeningAura) {
  CastBMageAura(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kBMage4FinishingBlow) {
  StunBMageTargets(user, request, skill, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kBMage4DarkGenesis) {
  StunBMageTargets(user, request, skill, result);
}

LONEMS_SKILL_HANDLER(SkillId::kBMage4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBMage4HeroWill) { CureMobDiseases(user); }

// CanReceivePartySkill keeps the party copy to Resistance members
LONEMS_SKILL_HANDLER(SkillId::kBMage4ForLiberty) {
  ApplyEpicAdventure(user, skill, level);
}

// TryDoingMagicAttack 0x14FD8BA: Enrage n % 100 caps the targets
LONEMS_SKILL_HANDLER(SkillId::kBMage4BattleRage) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kEnrage,
          data.x() * combat::kEnrageRateScale + data.mob_count(), skill, level,
          now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCr, data.z(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCrDamMin, data.y(),
                             skill, level, now),
  };
  for (stat::TemporaryStatEntry& entry : entries) {
    HoldUntilToggledOff(entry, now);
  }
  user.SetTemporaryStat(entries);
}

// TryDoingMeleeAttack 0x14E4E20 adds AttackCountX n lines to Finishing Blow
LONEMS_SKILL_HANDLER(SkillId::kBMage4BattleMaster) {
  const stat::TemporaryStatEntry lines =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAttackCountX,
                             skill.GetLevelData(level).attack_count(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&lines, 1));
}

// SetAddSkill 0x4A7470: its addAttack 32120055 follows by itself, free
LONEMS_ATTACK_HANDLER(SkillId::kBMage4SweepingStaff) {
  combat::OpenAddAttack(user, request.skill_id, request.skill_id,
                        constants::kSweepingStaffFollowUpWindow);
}

LONEMS_ATTACK_GATE(SkillId::kBMage4SweepingStaffIi) {
  return combat::TakeAddAttack(
      user, SkillIdValue(SkillId::kBMage4SweepingStaff), request.skill_id, now);
}

LONEMS_SKILL_USE_GATE(SkillId::kBMage4PartyShield) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return std::string_view("no field or no cast point");
  }
  if (std::abs(request.point->x - user.position().x) >
          constants::kCastPointSlack ||
      std::abs(request.point->y - user.position().y) >
          constants::kCastPointSlack) {
    return std::string_view("the cast point is far from the user");
  }
  if (field->affected_area_pool().CountOwned(user.character_id(),
                                             skill.skill_id()) == 0 &&
      field->affected_area_pool().areas().size() >=
          constants::kMaxAreasPerField) {
    return std::string_view("the field holds its most affected areas");
  }
  return std::nullopt;
}

// IsSmokeAreaByPoint 0x4BB950: the client skips mob hits in its party's area
LONEMS_SKILL_HANDLER(SkillId::kBMage4PartyShield) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, *request.point, IsFacingLeft(user));
  if (!rect) {
    util::LogWarn("[Skill] {} Party Shield level {} has no rect",
                  user.character_id(), level);
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> earlier =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*earlier, false, field->user_pool());
  }
  const stat::LearnedSkill persist =
      user.GetLearnedSkill(SkillIdValue(SkillId::kBMage4PartyShieldPersist));
  const stat::LearnedSkill enhance =
      user.GetLearnedSkill(SkillIdValue(SkillId::kBMage4PartyShieldEnhance));
  const field::AffectedAreaClock::time_point now =
      field::AffectedAreaClock::now();
  field::AffectedArea area;
  area.type = field::AffectedAreaType::kUserSkill;
  area.owner_id = user.character_id();
  area.skill_id = skill.skill_id();
  area.level = static_cast<uint8_t>(level);
  area.rect = *rect;
  area.x = static_cast<int16_t>(request.point->x);
  area.y = static_cast<int16_t>(request.point->y);
  area.option = enhance.learned() ? static_cast<uint32_t>(enhance.level) : 0;
  area.created = now;
  area.expires =
      now + std::chrono::seconds(
                data.time() + (persist.learned() ? persist.data().time() : 0));
  std::ignore = pool.Create(area, field->user_pool());
}

}  // namespace lonems::game::skill
