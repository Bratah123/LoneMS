#include "game/skill/explorer/magician/wizard_fire_poison.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
constexpr int32_t kMillisPerSecond = 1000;
// The 2100010 SkillValues: the fire attack's time, hit box, CP 146s left
constexpr size_t kIgniteAttackTimeValue = 0;
constexpr size_t kIgniteHitBoxValue = 1;
constexpr size_t kIgniteRequestsLeftValue = 2;
constexpr uint32_t kHitBoxFieldBits = 16;
// Firewalls one mage keeps out, so one caster cannot fill the field's areas
constexpr size_t kMaxOwnIgniteAreas = 8;

constexpr int32_t kIgniteSkill = SkillIdValue(SkillId::kWizardFirePoisonIgnite);
constexpr int32_t kPoisonMistSkill =
    SkillIdValue(SkillId::kMageFirePoisonPoisonMist);
constexpr int32_t kFlameHazeSkill =
    SkillIdValue(SkillId::kArchmageFirePoisonFlameHaze);
// The FlameHazeMark slots of 2121011
constexpr size_t kFlameHazeTimeValue = 0;
constexpr size_t kFlameHazePointValue = 1;
constexpr size_t kFlameHazeHasPointValue = 2;

struct HitBox {
  int16_t left = std::numeric_limits<int16_t>::max();
  int16_t top = std::numeric_limits<int16_t>::max();
  int16_t right = std::numeric_limits<int16_t>::min();
  int16_t bottom = std::numeric_limits<int16_t>::min();
};

[[nodiscard]] int64_t PackHitBox(const HitBox& box) {
  const std::array<int16_t, 4> fields = {box.left, box.top, box.right,
                                         box.bottom};
  uint64_t bits = 0;
  for (size_t index = 0; index < fields.size(); ++index) {
    bits |= uint64_t{static_cast<uint16_t>(fields[index])}
            << (index * kHitBoxFieldBits);
  }
  return std::bit_cast<int64_t>(bits);
}

[[nodiscard]] HitBox UnpackHitBox(const int64_t packed) {
  const auto bits = std::bit_cast<uint64_t>(packed);
  const auto field = [bits](const size_t index) {
    return static_cast<int16_t>(
        static_cast<uint16_t>(bits >> (index * kHitBoxFieldBits)));
  };
  return HitBox{
      .left = field(0), .top = field(1), .right = field(2), .bottom = field(3)};
}

[[nodiscard]] int64_t ToMillis(const std::chrono::steady_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

[[nodiscard]] const combat::AttackTarget* FindRequestTarget(
    const combat::AttackRequest& request, const uint32_t mob_id) {
  const std::span<const combat::AttackTarget> targets = request.target_list();
  const auto found =
      std::ranges::find(targets, mob_id, &combat::AttackTarget::mob_id);
  return found == targets.end() ? nullptr : &*found;
}

[[nodiscard]] int32_t CountOwnBurnsInRange(
    const field::Field& field, const user::User& user, const int32_t range,
    const std::chrono::steady_clock::time_point now) {
  const int64_t range_squared = int64_t{range} * range;
  int32_t count = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    const int64_t dx = int64_t{mob.x()} - user.position().x;
    const int64_t dy = int64_t{mob.y()} - user.position().y;
    if (mob.dead() || (dx * dx) + (dy * dy) > range_squared) {
      continue;
    }
    count += static_cast<int32_t>(std::ranges::count_if(
        mob.burned_infos(), [&](const mob::BurnedInfo& burn) {
          return burn.character_id == user.character_id() && burn.end > now;
        }));
  }
  return count;
}

}  // namespace

int64_t PackSkillValuePoint(const int16_t x, const int16_t y) {
  return std::bit_cast<int64_t>(
      uint64_t{static_cast<uint16_t>(x)} |
      (uint64_t{static_cast<uint16_t>(y)} << kHitBoxFieldBits));
}

field::FieldPoint UnpackSkillValuePoint(const int64_t packed) {
  const auto bits = std::bit_cast<uint64_t>(packed);
  return field::FieldPoint{
      .x = static_cast<int16_t>(static_cast<uint16_t>(bits)),
      .y = static_cast<int16_t>(
          static_cast<uint16_t>(bits >> kHitBoxFieldBits))};
}

void SetFlameHazeMark(user::User& user, const FlameHazeMark& mark) {
  std::ignore =
      user.SetSkillValue(kFlameHazeSkill, kFlameHazeTimeValue, mark.at_millis);
  std::ignore = user.SetSkillValue(
      kFlameHazeSkill, kFlameHazePointValue,
      mark.target ? PackSkillValuePoint(static_cast<int16_t>(mark.target->x),
                                        static_cast<int16_t>(mark.target->y))
                  : 0);
  std::ignore = user.SetSkillValue(kFlameHazeSkill, kFlameHazeHasPointValue,
                                   mark.target ? 1 : 0);
}

std::optional<FlameHazeMark> GetFlameHazeMark(const user::User& user) {
  const SkillValues& values = user.skill_values();
  const int64_t at_millis = values.Get(kFlameHazeSkill, kFlameHazeTimeValue);
  if (at_millis == 0) {
    return std::nullopt;
  }
  FlameHazeMark mark{.at_millis = at_millis, .target = std::nullopt};
  if (values.Get(kFlameHazeSkill, kFlameHazeHasPointValue) != 0) {
    mark.target = UnpackSkillValuePoint(
        values.Get(kFlameHazeSkill, kFlameHazePointValue));
  }
  return mark;
}

void ClearFlameHazeMark(user::User& user) {
  user.ClearSkillValues(kFlameHazeSkill);
}

SkillBurn MakeFirePoisonBurn(const user::User& user, const int32_t skill_id,
                             const wz::SkillLevelData& data,
                             const int32_t lines, const int32_t dot_bonus,
                             const int32_t time_bonus) {
  const stat::LearnedSkill burning =
      user.GetLearnedSkill(SkillIdValue(SkillId::kMageFirePoisonBurningMagic));
  return SkillBurn{.skill_id = skill_id,
                   .lines = std::max(lines, 1),
                   .dot = data.dot() + dot_bonus,
                   .interval_seconds = std::max(data.dot_interval(), 1),
                   .time_seconds = data.dot_time() + time_bonus +
                                   (burning.learned() ? burning.data().x() : 0),
                   .max_super_pos = 0};
}

SkillBurn MakePoisonMistBurn(const user::User& user, const int32_t level) {
  const wz::SkillEntry* mist = wz::SkillInfo::Get().GetSkill(kPoisonMistSkill);
  if (mist == nullptr) {
    return {};
  }
  const stat::LearnedSkill eruption = user.GetLearnedSkill(
      SkillIdValue(SkillId::kArchmageFirePoisonMystEruption));
  const stat::LearnedSkill cripple = user.GetLearnedSkill(
      SkillIdValue(SkillId::kArchmageFirePoisonPoisonMistCripple));
  const stat::LearnedSkill aftermath = user.GetLearnedSkill(
      SkillIdValue(SkillId::kArchmageFirePoisonPoisonMistAftermath));
  const int32_t dot_bonus = cripple.learned() ? cripple.data().dot() : 0;
  SkillBurn burn = MakeFirePoisonBurn(
      user, kPoisonMistSkill, mist->GetLevelData(level), 1, dot_bonus,
      aftermath.learned() ? aftermath.data().dot_time() : 0);
  if (eruption.learned()) {
    burn.dot = eruption.data().x() + dot_bonus;
  }
  return burn;
}

mob::BurnedInfo MakeLineBurn(const uint32_t character_id, const SkillBurn& burn,
                             const int64_t line_damage,
                             const std::chrono::steady_clock::time_point now) {
  const int32_t interval =
      std::max(burn.interval_seconds, 1) * kMillisPerSecond;
  const int32_t duration = std::max(burn.time_seconds, 0) * kMillisPerSecond;
  return mob::BurnedInfo{.character_id = character_id,
                         .skill_id = burn.skill_id,
                         .damage = util::ClampToInt32(std::max<int64_t>(
                             line_damage * burn.dot / kPercent, 1)),
                         .interval = interval,
                         .end = now + std::chrono::milliseconds(duration),
                         .dot_animation = interval + duration,
                         .dot_count = duration / interval,
                         .super_pos = 0,
                         .max_super_pos = 0};
}

int32_t GetMaxOwnPoisonMists(const user::User& user) {
  const int32_t eruption_id =
      SkillIdValue(SkillId::kArchmageFirePoisonMystEruption);
  const stat::LearnedSkill eruption = user.GetLearnedSkill(eruption_id);
  if (eruption.learned()) {
    return std::max(eruption.data().y(), 1);
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(eruption_id);
  return entry != nullptr ? std::max(entry->GetLevelData(1).y(), 1) : 1;
}

bool IsOwnPoisonMistIn(const field::AffectedArea& area, const uint32_t owner_id,
                       const field::AffectedAreaRect& rect) {
  return area.owner_id == owner_id && area.skill_id == kPoisonMistSkill &&
         rect.Contains(field::FieldPoint{.x = area.x, .y = area.y},
                       kMystEruptionRectSlack);
}

bool CreateAreaDotRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  delay = packet.Decode4();
  const uint16_t count = packet.Decode2();
  if (packet.failed() || count > rects.size()) {
    return false;
  }
  rect_count = count;
  for (field::AffectedAreaRect& rect : std::span(rects).first(rect_count)) {
    rect.left = static_cast<int32_t>(packet.Decode4());
    rect.top = static_cast<int32_t>(packet.Decode4());
    rect.right = static_cast<int32_t>(packet.Decode4());
    rect.bottom = static_cast<int32_t>(packet.Decode4());
  }
  return !packet.failed() && packet.remaining() == 0;
}

void OnUserCreateAreaDotRequest(
    user::User& user, const CreateAreaDotRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[Skill] {} area dot {} with {} rects refused: {}",
                  user.character_id(), request.skill_id, request.rect_count,
                  reason);
  };
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    refuse("not alive in a field");
    return;
  }
  if (request.skill_id != kIgniteSkill) {
    refuse("only Ignite creates its area with CP 146");
    return;
  }
  const stat::LearnedSkill ignite = user.GetLearnedSkill(kIgniteSkill);
  if (!ignite.learned()) {
    refuse("not learned");
    return;
  }
  const SkillValues& values = user.skill_values();
  const int64_t attack_at = values.Get(kIgniteSkill, kIgniteAttackTimeValue);
  const int64_t requests_left =
      values.Get(kIgniteSkill, kIgniteRequestsLeftValue);
  if (attack_at == 0 || requests_left <= 0 ||
      ToMillis(now) - attack_at > constants::kIgniteRequestWindow.count()) {
    refuse("no fire attack hit just before");
    return;
  }
  if (request.rect_count == 0) {
    refuse("no rect");
    return;
  }
  const wz::SkillLevelData data = ignite.data();
  const HitBox box = UnpackHitBox(values.Get(kIgniteSkill, kIgniteHitBoxValue));
  for (const field::AffectedAreaRect& rect : request.rect_list()) {
    if (rect.left >= rect.right || rect.top >= rect.bottom ||
        int64_t{rect.right} - rect.left > data.rb_x() - data.lt_x() ||
        int64_t{rect.bottom} - rect.top > data.rb_y() - data.lt_y()) {
      refuse("a rect larger than the level's lt / rb");
      return;
    }
    const int64_t center_x = (int64_t{rect.left} + rect.right) / 2;
    const int64_t center_y = (int64_t{rect.top} + rect.bottom) / 2;
    if (center_x < box.left - constants::kIgniteRectSlack ||
        center_x > box.right + constants::kIgniteRectSlack ||
        center_y < box.top - constants::kIgniteRectSlack ||
        center_y > box.bottom + constants::kIgniteRectSlack) {
      refuse("a rect away from every mob the fire attack hit");
      return;
    }
  }
  if (requests_left > 1) {
    std::ignore = user.SetSkillValue(kIgniteSkill, kIgniteRequestsLeftValue,
                                     requests_left - 1);
  } else {
    user.ClearSkillValues(kIgniteSkill);
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  for (const field::AffectedAreaRect& rect : request.rect_list()) {
    while (pool.CountOwned(user.character_id(), kIgniteSkill) >=
           kMaxOwnIgniteAreas) {
      const std::optional<field::ObjectId> oldest =
          pool.FindOldestOwned(user.character_id(), kIgniteSkill);
      if (!oldest) {
        break;
      }
      pool.Remove(*oldest, false, field->user_pool());
    }
    field::AffectedArea area;
    area.owner_id = user.character_id();
    area.skill_id = kIgniteSkill;
    area.level = static_cast<uint8_t>(
        std::clamp(ignite.level, 0,
                   static_cast<int32_t>(std::numeric_limits<uint8_t>::max())));
    area.rect = rect;
    area.x = static_cast<int16_t>((int64_t{rect.left} + rect.right) / 2);
    area.y = static_cast<int16_t>((int64_t{rect.top} + rect.bottom) / 2);
    area.created = now;
    area.expires = now + std::chrono::seconds(data.time());
    if (pool.Create(area, field->user_pool()) == nullptr) {
      return;
    }
  }
}

// TryDoingMagicAttack 0x14FAE10 rolls Ignite per target a fire attack hit
LONEMS_SKILL_EVENT(SkillId::kWizardFirePoisonIgnite,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || attack.result == nullptr || attack.request == nullptr ||
      attack.request->type != combat::AttackType::kMagic ||
      attack.request->area_dot || !combat::IsFireMagicSkill(attack.skill_id)) {
    return;
  }
  HitBox box;
  int64_t hits = 0;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    const combat::AttackTarget* sent =
        FindRequestTarget(*attack.request, target.mob_id);
    if (target.damage <= 0 || sent == nullptr) {
      continue;
    }
    box.left = std::min(box.left, sent->x);
    box.top = std::min(box.top, sent->y);
    box.right = std::max(box.right, sent->x);
    box.bottom = std::max(box.bottom, sent->y);
    ++hits;
  }
  if (hits == 0) {
    return;
  }
  std::ignore = user.SetSkillValue(skill.skill_id(), kIgniteAttackTimeValue,
                                   ToMillis(std::chrono::steady_clock::now()));
  std::ignore =
      user.SetSkillValue(skill.skill_id(), kIgniteHitBoxValue, PackHitBox(box));
  std::ignore =
      user.SetSkillValue(skill.skill_id(), kIgniteRequestsLeftValue, hits);
}

// Its text: x percent per own burn on a mob in range, up to y burns
LONEMS_SKILL_EVENT(SkillId::kWizardFirePoisonElementalDrain,
                   SkillEvent::kFieldTick) {
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const int32_t count =
      user.dead()
          ? 0
          : std::min(CountOwnBurnsInRange(*field, user, data.range(), now),
                     std::max(data.y(), 0));
  const int32_t shown =
      user.temporary_stats().GetReason(CharacterTemporaryStat::kDotBasedBuff) ==
              skill.skill_id()
          ? user.temporary_stats().GetValue(
                CharacterTemporaryStat::kDotBasedBuff)
          : 0;
  if (count == shown) {
    return;
  }
  if (count == 0) {
    user.ResetTemporaryStat(skill.skill_id());
    return;
  }
  stat::TemporaryStatEntry drain = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDotBasedBuff, count, skill, level, now);
  HoldUntilToggledOff(drain, now);
  drain.caster_only = true;
  user.SetTemporaryStat(std::span(&drain, 1));
}

LONEMS_ATTACK_HANDLER(SkillId::kWizardFirePoisonPoisonBreath) {
  BurnHitMobsOnProp(user, result,
                    MakeFirePoisonBurn(user, request.skill_id, skill,
                                       request.hit_count, 0, 0),
                    {}, skill.prop(), true);
}

}  // namespace lonems::game::skill
