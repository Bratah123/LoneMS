#include "game/skill/explorer/pirate/gunslinger.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr auto kScurvySummonsCrew = std::to_array<SkillId>({
    SkillId::kGunslingerScurvySummons1012,
    SkillId::kGunslingerScurvySummons1013,
    SkillId::kGunslingerScurvySummons1014,
});
// The 5201012 SkillValues slot, the crew member the last cast made
constexpr size_t kLastScurvyCrewValue = 0;
// The 5201011 SkillValues slot, the steady ms of the last Wings jump
constexpr size_t kWingsJumpTimeValue = 0;

}  // namespace

int32_t GetLiveCrewBits(const user::User& user) {
  int32_t bits = 0;
  for (size_t i = 0; i < kAllAboardCrew.size(); ++i) {
    if (user.summoned().FindSummoned(SkillIdValue(kAllAboardCrew[i])) !=
        nullptr) {
      bits |= 1 << i;
    }
  }
  return bits;
}

// PDamageForPvM 0xD30710, GetPAD 0xD0C695 and the others read these bits
void RebuildSpiritLink(user::User& user) {
  const stat::LearnedSkill ahoy =
      user.skills().GetLearnedSkill(SkillIdValue(SkillId::kCaptainAhoyMateys));
  const int32_t bits = GetLiveCrewBits(user);
  const summoned::SummonedClock::time_point now =
      summoned::SummonedClock::now();
  summoned::SummonedClock::time_point last_expire = now;
  for (const SkillId crew : kAllAboardCrew) {
    const summoned::Summoned* summoned =
        user.summoned().FindSummoned(SkillIdValue(crew));
    if (summoned != nullptr && summoned->expires()) {
      last_expire = std::max(last_expire, summoned->expire());
    }
  }
  if (!ahoy.learned() || bits == 0 || last_expire <= now) {
    if (user.buffs().temporary_stats().IsSet(
            CharacterTemporaryStat::kSpiritLink)) {
      user.buffs().ResetTemporaryStat(
          SkillIdValue(SkillId::kCaptainAhoyMateys));
    }
    return;
  }
  stat::TemporaryStatEntry link = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kSpiritLink, bits, *ahoy.entry, ahoy.level, now);
  link.duration_ms = static_cast<int32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(last_expire - now)
          .count());
  link.expire = last_expire;
  user.buffs().SetTemporaryStat(std::span(&link, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kGunslingerGunBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// GetNoBulletConsumeItemID 0x14964A0 sends only a bullet whose stacks total it
LONEMS_SKILL_USE_GATE(SkillId::kGunslingerInfinityBlast) {
  const int32_t item_id = request.bullet_item_id;
  if (!item::IsPelletItem(item_id) || item::IsPelletFireItem(item_id) ||
      item::IsPelletIceItem(item_id) ||
      inventory::GetItemCount(user.character_data(), item_id) <
          skill.GetLevelData(level).bullet_consume()) {
    return std::string_view("too few bullets of the sent item");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kGunslingerInfinityBlast) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t item_id = request.bullet_item_id;
  if (!item::IsPelletItem(item_id) || data.bullet_consume() <= 0) {
    util::LogWarn("[Skill] {} Infinity Blast with item {} set nothing",
                  user.character_id(), item_id);
    return;
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = inventory::RemoveItemAcrossStacks(user.character_data(), item_id,
                                                 data.bullet_consume(),
                                                 util::NowUnixMillis());
  if (!change) {
    util::LogWarn(
        "[Skill] {} Infinity Blast with item {} set nothing: fewer than {} "
        "bullets",
        user.character_id(), item_id, data.bullet_consume());
    return;
  }
  user.inventory().ApplyInventoryChange(*change, false);
  const stat::TemporaryStatEntry blast =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNoBulletConsume,
                             item_id - constants::kInfinityBlastItemBase, skill,
                             level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&blast, 1));
}

// DoActiveSkill_BoundJump 0x1548787 sends it once per jump chain
LONEMS_SKILL_HANDLER(SkillId::kGunslingerWings1011) {
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kWingsJumpTimeValue, util::NowSteadyMillis());
}

// TryDoingWings 0x14AB180 glides only while the jump's add attack is armed
LONEMS_SKILL_USE_GATE(SkillId::kGunslingerWings1005) {
  const int32_t jump_id = SkillIdValue(SkillId::kGunslingerWings1011);
  const wz::SkillEntry* jump = wz::SkillInfo::Get().GetSkill(jump_id);
  const int64_t jumped =
      user.skills().skill_values().Get(jump_id, kWingsJumpTimeValue);
  const int64_t permit =
      int64_t{jump != nullptr ? jump->add_attack_permit_time() : 0} +
      constants::kWingsGlideSlack.count();
  if (jumped == 0 || util::NowSteadyMillis() - jumped > permit) {
    return std::string_view("no Wings jump armed the glide");
  }
  return std::nullopt;
}

// TryDoingWings 0x14AB180 glides on the client, no stat
LONEMS_SKILL_HANDLER(SkillId::kGunslingerWings1005) {}

// DoActiveSkill_Summon 0x153E2D2 removed the old crew, its text picks one
LONEMS_SUMMONED_CAST(SkillId::kGunslingerScurvySummons1012) {
  for (const SkillId crew : kScurvySummonsCrew) {
    std::ignore = user.summoned().RemoveSummoned(
        SkillIdValue(crew), summoned::SummonedLeaveType::kDefault);
  }
  const int32_t cast_id = skill.skill_id();
  const auto last = static_cast<int32_t>(
      user.skills().skill_values().Get(cast_id, kLastScurvyCrewValue));
  std::array<int32_t, kScurvySummonsCrew.size()> choices{};
  size_t count = 0;
  for (const SkillId crew : kScurvySummonsCrew) {
    if (SkillIdValue(crew) != last) {
      choices[count++] = SkillIdValue(crew);
    }
  }
  const field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  const size_t index = rng != nullptr ? static_cast<size_t>(rng->NextInt(
                                            0, static_cast<int32_t>(count) - 1))
                                      : 0;
  std::ignore = user.skills().SetSkillValue(cast_id, kLastScurvyCrewValue,
                                            choices[index]);
  summoned::SummonedCast cast;
  cast.skill_ids[cast.count++] = choices[index];
  return cast;
}

// CSummoned::Init 0xD61547 skips the owner chase only for walk smart
LONEMS_SUMMONED_TYPE(SkillId::kGunslingerScurvySummons1012,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kGunslingerScurvySummons1013,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kGunslingerScurvySummons1014,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kValkyrieAllAboard15,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kValkyrieAllAboard16,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kValkyrieAllAboard17,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kValkyrieAllAboard18,
                     summoned::MoveAbility::kWalkSmart,
                     summoned::AssistType::kAttack);

}  // namespace lonems::game::skill
