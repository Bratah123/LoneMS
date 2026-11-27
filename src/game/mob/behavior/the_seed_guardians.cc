#include "game/mob/behavior/the_seed_guardians.h"

#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "game/mob/mob.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {

namespace {

// MobSkill.img 216 level 1, the FixDamRBuff level the guardians' own tiers show
constexpr int32_t kGuardianFixDamRBuffLevel = 1;

[[nodiscard]] std::optional<uint8_t> CommandableSlotOf(
    const wz::MobTemplate& mob_template, const wz::WzProperty list) {
  for (const wz::WzProperty child : list) {
    const std::string_view name = child.name();
    size_t index = 0;
    const auto [end, error] =
        std::from_chars(name.data(), name.data() + name.size(), index);
    if (error != std::errc{} || end != name.data() + name.size() ||
        child.GetInt() <= 0) {
      continue;
    }
    if (const std::optional<MobSkillSlot> slot =
            MakeMobSkillSlot(mob_template, index)) {
      return slot->index;
    }
  }
  return std::nullopt;
}

[[nodiscard]] int64_t GuardianPointDistanceSquared(
    const wz::MobTeleportPoint& point, const int32_t x, const int32_t y) {
  const int64_t dx = int64_t{point.x} - x;
  const int64_t dy = int64_t{point.y} - y;
  return (dx * dx) + (dy * dy);
}

}  // namespace

const wz::MobSkillLevelData* FindOwnSkillLevel(
    const wz::MobTemplate& mob_template, const int32_t skill) {
  for (const wz::MobSkillInfo& entry : mob_template.skills()) {
    if (entry.skill == skill) {
      return wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill,
                                                       entry.level);
    }
  }
  return nullptr;
}

std::optional<CastingBar> FindCastingBar(const wz::MobTemplate& mob_template,
                                         const int32_t level) {
  const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
  for (size_t slot = 0; slot < skills.size(); ++slot) {
    const wz::MobSkillInfo& entry = skills[slot];
    if (!IsMobCastingBarSkill(entry.skill) || entry.level != level ||
        slot > std::numeric_limits<uint8_t>::max()) {
      continue;
    }
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
    if (data == nullptr || data->GetInterval() <= 0 ||
        data->casting_time <= 0) {
      return std::nullopt;
    }
    return CastingBar{.slot = static_cast<uint8_t>(slot),
                      .interval = std::chrono::seconds(data->GetInterval()),
                      .casting = std::chrono::milliseconds(data->casting_time),
                      .hp_below = data->GetHpBelow(),
                      .succeed_slot = CommandableSlotOf(
                          mob_template, data->property["succeed"]["skill"]),
                      .failed_slot = CommandableSlotOf(
                          mob_template, data->property["failed"]["skill"])};
  }
  return std::nullopt;
}

MobCastingFollowUp SucceedFollowUpOf(const CastingBar& bar) {
  return bar.succeed_slot.has_value()
             ? MobCastingFollowUp::Skill(*bar.succeed_slot)
             : MobCastingFollowUp{};
}

CastingBarStep CastingBarCycle::Advance(const MobStatClock::time_point now,
                                        const uint8_t hp_percent) {
  if (now < due()) {
    return CastingBarStep::kNone;
  }
  if (casting()) {
    Rest(now);
    return CastingBarStep::kSucceeded;
  }
  if (bar_.hp_below != 0 && std::cmp_greater(hp_percent, bar_.hp_below)) {
    Rest(now);
    return CastingBarStep::kNone;
  }
  Begin(now);
  return CastingBarStep::kStarted;
}

bool CastingBarCycle::Interrupt(const MobStatClock::time_point now) {
  if (!casting()) {
    return false;
  }
  Rest(now);
  return true;
}

bool CastingBarCycle::TakeDamage(const int64_t dealt, const int64_t max_hp,
                                 const MobStatClock::time_point now) {
  return cast_.TakeDamage(dealt, max_hp) && Interrupt(now);
}

bool CastingBarCycle::TakeStatus(const MobStatFlags& set,
                                 const MobStatClock::time_point now) {
  return cast_.BreaksOnStatus(set) && Interrupt(now);
}

size_t ReadGuardianBuffTiers(const wz::MobTemplate& mob_template,
                             GuardianBuffTiers& out) {
  const wz::WzProperty buff = mob_template.info()["buff"];
  size_t count = 0;
  for (; count < out.size(); ++count) {
    const wz::WzProperty row = buff[std::to_string(count)];
    if (!row.valid()) {
      break;
    }
    GuardianBuffTier& tier = out[count];
    tier.fixed_dam_r = row.GetInt("fixedDamR", 0);
    tier.self_dot = row["selfDot"].GetLong(0);
    tier.self_dot_time_ms = row.GetInt("selfDotTime", 0);
    tier.add_rect_time_ms = row.GetInt("addRectTime", 0);
    const wz::WzProperty rect = row["addRect"];
    tier.has_rect = rect.valid();
    if (tier.has_rect) {
      const wz::WzVector lt = rect["lt"].GetVector();
      const wz::WzVector rb = rect["rb"].GetVector();
      tier.rect =
          MobRect{.left = lt.x, .top = lt.y, .right = rb.x, .bottom = rb.y};
    }
  }
  return count;
}

MobTemporaryStatEntry MakeGuardianFixDamR(const int32_t percent) {
  return MobTemporaryStatEntry{
      .stat = MobStatFlag::kFixDamRBuff,
      .value = percent,
      .reason = MobSkillReason(MobSkillIdValue(MobSkillId::kFixDamRBuff),
                               kGuardianFixDamRBuffLevel),
      .expire = kIndefiniteMobStatExpiry};
}

std::span<const wz::MobTeleportPoint> MobTeleportPointsOf(
    const int32_t field_id) {
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
  return field == nullptr ? std::span<const wz::MobTeleportPoint>{}
                          : field->mob_teleport_points();
}

std::optional<int32_t> FarthestMobTeleportPoint(const int32_t field_id,
                                                const int32_t x,
                                                const int32_t y) {
  const std::span<const wz::MobTeleportPoint> points =
      MobTeleportPointsOf(field_id);
  std::optional<int32_t> best;
  int64_t best_distance = -1;
  for (size_t index = 0; index < points.size(); ++index) {
    const int64_t distance = GuardianPointDistanceSquared(points[index], x, y);
    if (distance > best_distance) {
      best_distance = distance;
      best = static_cast<int32_t>(index);
    }
  }
  return best;
}

}  // namespace lonems::game::mob
