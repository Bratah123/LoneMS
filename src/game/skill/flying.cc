#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CUserLocal::DoActiveSkill 0x154B2B0 sends these through DoActiveSkill_Flying
constexpr auto kSoaringSkills = std::to_array<SkillId>({
    SkillId::kNoviceSoaring,
    SkillId::kNoblesseSoaring,
    SkillId::kLegendSoaring,
    SkillId::kEvanJrSoaring,
    SkillId::kMercedesJrSoaring,
    SkillId::kPhantomJrSoaring,
    SkillId::kLuminousJrSoaring,
    SkillId::kHiddenJrSoaring,
    SkillId::kCitizenSoaring,
    SkillId::kDSlayerJrSoaring,
    SkillId::kResHybridJrSoaring,
    SkillId::kHayatoJrSoaring,
    SkillId::kKannaJrSoaring,
    SkillId::kMichael0Soaring,
    SkillId::kKaiserJrSoaring,
    SkillId::kABursterJrSoaring,
    SkillId::kZeroJrSoaring,
    SkillId::kBeastTamerJrSoaring,
});

// The Soaring id's SkillValues: the steady ms the next MP drain is due
constexpr size_t kNextDrainSlot = 0;
constexpr int64_t kNoDrainDue = 0;

std::optional<std::string_view> CheckSoaring(const user::User& user,
                                             const wz::SkillEntry&, int32_t,
                                             const SkillUseRequest&) {
  const field::Field* field = user.field();
  if (field == nullptr || !field->field_template().IsPermitMapFlyingSkill()) {
    return "the field does not permit flying";
  }
  return std::nullopt;
}

// CUserLocal::DoActiveSkill_Flying 0x153F740
void CastSoaring(user::User& user, const wz::SkillEntry& skill,
                 const int32_t level, const SkillUseRequest&) {
  stat::TemporaryStatEntry flying = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kFlying, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  // Skill.wz gives no time: it lasts until CP 230 or a field without flight
  flying.expire = stat::TemporaryStatClock::time_point::max();
  user.buffs().SetTemporaryStat(std::span(&flying, 1));
  static_cast<void>(user.skills().SetSkillValue(
      skill.skill_id(), kNextDrainSlot,
      util::NowSteadyMillis() + util::kMillisPerSecond));
}

// Skill.wz y is the MP Soaring costs each second, which the client never takes
void DrainSoaring(user::User& user, const wz::SkillEntry& skill,
                  const int32_t level, SkillEventData&) {
  const int32_t skill_id = skill.skill_id();
  const stat::TemporaryStatEntry* flying =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kFlying);
  if (flying == nullptr || flying->reason != skill_id || level <= 0) {
    if (user.skills().skill_values().Has(skill_id)) {
      user.skills().ClearSkillValues(skill_id);
    }
    return;
  }
  const int64_t now = util::NowSteadyMillis();
  const int64_t due =
      user.skills().skill_values().Get(skill_id, kNextDrainSlot);
  if (due != kNoDrainDue && now < due) {
    return;
  }
  static_cast<void>(user.skills().SetSkillValue(skill_id, kNextDrainSlot,
                                                now + util::kMillisPerSecond));
  if (due == kNoDrainDue) {
    return;
  }
  const int32_t drain = skill.GetLevelData(level).y();
  if (drain <= 0) {
    return;
  }
  if (user.character_data().character_stat().mp < drain) {
    user.skills().ClearSkillValues(skill_id);
    user.buffs().ResetTemporaryStatByStat(CharacterTemporaryStat::kFlying);
    return;
  }
  user.stat().IncMp(-drain);
}

[[maybe_unused]] const bool kSoaringRegistered = [] {
  for (const SkillId soaring : kSoaringSkills) {
    RegisterSkillUseGate(SkillIdValue(soaring), &CheckSoaring);
    RegisterSkillHandler(SkillIdValue(soaring), &CastSoaring);
    RegisterSkillEvent(SkillIdValue(soaring), SkillEvent::kFieldTick,
                       &DrainSoaring);
  }
  return true;
}();

}  // namespace

}  // namespace lonems::game::skill
