#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/summoned_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/explorer/magician/wizard_fire_poison.h"
#include "game/skill/sengoku/kanna/kanna_combat.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/packet.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;
using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
constexpr int32_t kSoulBombSkill = SkillIdValue(SkillId::kKanna2SoulBomb);
// 42001000 and its Skill.wz addAttack chain 42001005 -> 42001006
constexpr std::array kShikigamiHauntingSkills = {
    SkillId::kKannaShikigamiHaunting,
    SkillId::kUnknownKannaSkill1005,
    SkillId::kUnknownKannaSkill1006,
};
// 42100007's SkillValues: the expiry, pending and count, then two points each
constexpr size_t kSoulBombHeaderValue = 0;
constexpr size_t kSoulBombFirstPointsValue = 1;
constexpr size_t kSoulBombPointsPerValue = 2;
constexpr int kSoulBombPendingShift = 44;
constexpr int kSoulBombCountShift = 60;
constexpr int64_t kSoulBombExpiryMask =
    (int64_t{1} << kSoulBombPendingShift) - 1;
constexpr int64_t kSoulBombPendingMask = 0xFFFF;
// Kills this close together each get an LP 734 the client answers in turn
constexpr uint32_t kMaxPendingSoulBombs = 8;
constexpr int64_t kSoulBombCountMask = 0xF;
constexpr int kSoulBombPointShift = 32;
constexpr int kSoulBombAxisShift = 16;
constexpr uint64_t kSoulBombAxisMask = 0xFFFF;
// The LP 734 the client answers at once with its CP 107, so a short wait
constexpr std::chrono::milliseconds kSoulBombTicketLifetime{3000};
// 0x1544B5D: the u16 -> ATTACKINFO+20, each target's hit delay
constexpr std::chrono::milliseconds kSoulBombHitDelay{0};
// The 42100010 CP 229 leaves in the same call as the rush's CP 105
constexpr std::chrono::milliseconds kCharmSummonWindow{1000};
// CSummoned_TryDoingMobPull 0xD49200's CP 505 lists at most 5 mobs
constexpr size_t kMaxCharmPullTargets = 5;
// Nimbus Curse's SkillValues: the mean line of the cast, for the cloud's dot
constexpr size_t kNimbusCurseLineValue = 0;

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

[[nodiscard]] int64_t PackPoint(const combat::AttackPoint& point) {
  return static_cast<int64_t>(
      (static_cast<uint64_t>(static_cast<uint16_t>(point.x))
       << kSoulBombAxisShift) |
      static_cast<uint16_t>(point.y));
}

[[nodiscard]] combat::AttackPoint UnpackPoint(const uint64_t packed) {
  return {.x = static_cast<int16_t>((packed >> kSoulBombAxisShift) &
                                    kSoulBombAxisMask),
          .y = static_cast<int16_t>(packed & kSoulBombAxisMask)};
}

void StoreSoulBombHeader(user::User& user, const SoulBombTicket& ticket) {
  const int64_t header =
      (ticket.expires_millis & kSoulBombExpiryMask) |
      ((static_cast<int64_t>(ticket.pending) & kSoulBombPendingMask)
       << kSoulBombPendingShift) |
      ((static_cast<int64_t>(ticket.count) & kSoulBombCountMask)
       << kSoulBombCountShift);
  std::ignore =
      user.SetSkillValue(kSoulBombSkill, kSoulBombHeaderValue, header);
}

void StoreSoulBombTicket(user::User& user, const SoulBombTicket& ticket) {
  for (size_t index = 0; index < kMaxSoulBombPoints;
       index += kSoulBombPointsPerValue) {
    const int64_t first = PackPoint(ticket.points[index]);
    const int64_t second = PackPoint(ticket.points[index + 1]);
    std::ignore = user.SetSkillValue(
        kSoulBombSkill,
        kSoulBombFirstPointsValue + (index / kSoulBombPointsPerValue),
        first | (second << kSoulBombPointShift));
  }
  StoreSoulBombHeader(user, ticket);
}

[[nodiscard]] uint8_t ClampLevel(const int32_t level) {
  return static_cast<uint8_t>(
      std::clamp<int32_t>(level, 0, std::numeric_limits<uint8_t>::max()));
}

}  // namespace

SoulBombTicket GetSoulBombTicket(const SkillValues& values) {
  SoulBombTicket ticket;
  const int64_t header = values.Get(kSoulBombSkill, kSoulBombHeaderValue);
  ticket.expires_millis = header & kSoulBombExpiryMask;
  ticket.delay = kSoulBombHitDelay;
  ticket.pending = static_cast<uint32_t>((header >> kSoulBombPendingShift) &
                                         kSoulBombPendingMask);
  ticket.count = std::min(
      static_cast<size_t>((header >> kSoulBombCountShift) & kSoulBombCountMask),
      kMaxSoulBombPoints);
  for (size_t index = 0; index < ticket.count; ++index) {
    const auto packed = static_cast<uint64_t>(values.Get(
        kSoulBombSkill,
        kSoulBombFirstPointsValue + (index / kSoulBombPointsPerValue)));
    ticket.points[index] = UnpackPoint(index % kSoulBombPointsPerValue == 0
                                           ? packed
                                           : packed >> kSoulBombPointShift);
  }
  return ticket;
}

bool IsShikigamiHauntingSkill(const int32_t skill_id) {
  return std::ranges::contains(kShikigamiHauntingSkills,
                               static_cast<SkillId>(skill_id));
}

bool HoldsShikigamiBuff(const user::User& user, const int32_t skill_id) {
  return user.temporary_stats().GetReason(
             CharacterTemporaryStat::kNightLordMark) == skill_id;
}

void CastShikigamiBuff(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level, const int32_t value) {
  const stat::TemporaryStatEntry buff =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNightLordMark, value,
                             skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&buff, 1));
}

const combat::AttackResult* GetShikigamiBuffAttack(
    const user::User& user, const int32_t skill_id,
    const SkillEventData::AttackResolved& resolved) {
  if (resolved.result == nullptr || user.dead() ||
      !IsShikigamiHauntingSkill(resolved.skill_id) ||
      !HoldsShikigamiBuff(user, skill_id)) {
    return nullptr;
  }
  return resolved.result;
}

void ReflectFoxfire(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level,
                    const SkillEventData::MobHitReflected& hit) {
  field::Field* field = user.field();
  const stat::TemporaryStatEntry* barrier =
      user.temporary_stats().Get(CharacterTemporaryStat::kFireBarrier);
  if (level <= 0 || field == nullptr || hit.skill_id != skill.skill_id() ||
      barrier == nullptr || barrier->reason != skill.skill_id()) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const int64_t by_hp = int64_t{std::min(hit.hit_damage, hit.hp_before_hit)} *
                        skill.GetLevelData(level).x() / kPercent;
  const int64_t amount =
      std::min({int64_t{hit.damage}, by_hp, mob->max_hp() / 2});
  if (amount < hit.damage) {
    util::LogWarn("[Kanna] {} Foxfire reflected {} at mob {}, at most {}",
                  user.character_id(), hit.damage, hit.mob_id, amount);
  }
  if (amount <= 0) {
    return;
  }
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = user.character_id(),
                              .amount = amount,
                              .source = mob::MobDamageSource::kAttack,
                              .show_hp_to = &user},
      field::FieldClock::now());
}

// TryDoingMeleeAttack 0x14F1C82 sends 42100010's CP 229 after this rush
LONEMS_ATTACK_HANDLER(SkillId::kKanna2ShikigamiCharm) {
  GrantAttackPermit(user, request.skill_id, std::chrono::steady_clock::now());
}

LONEMS_SKILL_USE_GATE(SkillId::kUnknownKanna2Skill10) {
  const int64_t granted = user.skill_values().Get(
      SkillIdValue(SkillId::kKanna2ShikigamiCharm), kAttackPermitValue);
  const int64_t elapsed = util::NowSteadyMillis() - granted;
  if (granted <= 0 || elapsed < 0 || elapsed > kCharmSummonWindow.count()) {
    return std::string_view("no Shikigami Charm rush just before");
  }
  return std::nullopt;
}

// The summon itself is made at the CP 229's spot, one per user
LONEMS_SKILL_HANDLER(SkillId::kUnknownKanna2Skill10) {
  user.ClearSkillValues(SkillIdValue(SkillId::kKanna2ShikigamiCharm));
}

LONEMS_SUMMONED_TYPE(SkillId::kUnknownKanna2Skill10,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kUnknownMobPull);

// TryDoingMobPull: u8 n, n mob ids. Speed x and ACC y for time s, once a mob
LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kUnknownKanna2Skill10,
                              SkillId::kUnknownKanna2Skill10) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return false;
  }
  net::InPacket tail(request.tail);
  const uint8_t count = tail.Decode1();
  if (tail.failed() || count > kMaxCharmPullTargets ||
      tail.remaining() != size_t{count} * sizeof(uint32_t)) {
    util::LogWarn("[Kanna] {} charm pull with a bad tail of {} bytes",
                  user.character_id(), request.tail.size());
    return false;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const summoned::SummonedAttackInfo* info =
      summoned::GetSummonedAttackInfo(skill.skill_id());
  const auto expire =
      field::FieldClock::now() + std::chrono::seconds(data.time());
  const std::array<mob::MobTemporaryStatEntry, 2> pull = {{
      {.stat = mob::MobStatFlag::kSpeed,
       .value = data.x(),
       .reason = skill.skill_id(),
       .expire = expire},
      {.stat = mob::MobStatFlag::kACC,
       .value = -data.y(),
       .reason = skill.skill_id(),
       .expire = expire},
  }};
  bool pulled = false;
  for (uint8_t index = 0; index < count; ++index) {
    const uint32_t mob_id = tail.Decode4();
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const mob::MobTemporaryStatEntry* speed =
        mob->GetTemporaryStat(mob::MobStatFlag::kSpeed);
    if (speed != nullptr && speed->reason == skill.skill_id()) {
      continue;
    }
    if (info != nullptr && info->has_range) {
      const int32_t dx = mob->x() - summoned.x();
      const int32_t dy = mob->y() - summoned.y();
      const int32_t reach_x =
          std::max(std::abs(info->lt_x), std::abs(info->rb_x)) +
          constants::kSummonedPositionSlackX;
      const int32_t reach_y =
          std::max(std::abs(info->lt_y), std::abs(info->rb_y)) +
          constants::kSummonedPositionSlackY;
      if (std::abs(dx) > reach_x || std::abs(dy) > reach_y) {
        util::LogWarn("[Kanna] {} charm pull of mob {} out of reach",
                      user.character_id(), mob_id);
        continue;
      }
    }
    pulled =
        field->SetMobTemporaryStat(mob_id, pull, field::FieldClock::now()) ||
        pulled;
  }
  return pulled;
}

LONEMS_SKILL_HANDLER(SkillId::kKanna2RadiantPeacock) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKanna2BurningShikigamiHaunting) {
  CastShikigamiBuff(user, skill, level, kShikigamiBuffNoDamageR);
}

LONEMS_SKILL_EVENT(SkillId::kKanna2BurningShikigamiHaunting,
                   SkillEvent::kAttackResolved) {
  const combat::AttackResult* result =
      GetShikigamiBuffAttack(user, skill.skill_id(), event.attack_resolved);
  if (result == nullptr || level <= 0) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const SkillBurn burn{
      .skill_id = skill.skill_id(),
      .lines = std::max<int32_t>(event.attack_resolved.request != nullptr
                                     ? event.attack_resolved.request->hit_count
                                     : 1,
                                 1),
      .dot = data.dot(),
      .interval_seconds = std::max(data.dot_interval(), 1),
      .time_seconds = data.dot_time()};
  BurnHitMobsOnProp(user, *result, burn, {}, data.prop(), true);
}

// The cloud at the user rains the dot on mobs inside, lt2 / rb2 for time s
LONEMS_ATTACK_HANDLER(SkillId::kKanna2NimbusCurse) {
  field::Field* field = user.field();
  const int32_t level = user.GetLearnedSkill(request.skill_id).level;
  if (field == nullptr || user.dead() || level <= 0) {
    return;
  }
  const field::FieldPoint point{.x = user.position().x, .y = user.position().y};
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillSecondRect(skill, point, request.left);
  if (!rect) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> oldest =
             pool.FindOldestOwned(user.character_id(), request.skill_id)) {
    pool.Remove(*oldest, false, field->user_pool());
  }
  field::AffectedArea area;
  area.owner_id = user.character_id();
  area.skill_id = request.skill_id;
  area.level = ClampLevel(level);
  area.rect = *rect;
  area.x = static_cast<int16_t>(point.x);
  area.y = static_cast<int16_t>(point.y);
  area.flip = !request.left;
  area.created = now;
  area.expires = now + std::chrono::seconds(skill.time());
  std::ignore = pool.Create(area, field->user_pool());
  const int64_t lines = std::max<int64_t>(request.hit_count, 1);
  int64_t line_sum = 0;
  int64_t damaged = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (target.damage > 0) {
      line_sum += target.damage / lines;
      ++damaged;
    }
  }
  if (damaged > 0) {
    std::ignore = user.SetSkillValue(request.skill_id, kNimbusCurseLineValue,
                                     line_sum / damaged);
  }
}

LONEMS_AFFECTED_AREA_TICK(SkillId::kKanna2NimbusCurse) {
  const user::User* owner = field.user_pool().Find(area.owner_id);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (owner == nullptr || owner->dead() || skill == nullptr) {
    return;
  }
  const int64_t line =
      owner->skill_values().Get(area.skill_id, kNimbusCurseLineValue);
  const wz::SkillLevelData data = skill->GetLevelData(area.level);
  const SkillBurn burn{.skill_id = area.skill_id,
                       .dot = data.dot(),
                       .interval_seconds = std::max(data.dot_interval(), 1),
                       .time_seconds = data.dot_time()};
  if (line <= 0 || burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const mob::BurnedInfo info = MakeLineBurn(area.owner_id, burn, line, now);
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (mob.dead() ||
        !area.rect.Contains(field::FieldPoint{.x = mob.x(), .y = mob.y()}) ||
        std::ranges::any_of(
            mob.burned_infos(), [&](const mob::BurnedInfo& held) {
              return held.character_id == area.owner_id &&
                     held.skill_id == area.skill_id && held.end > now;
            })) {
      continue;
    }
    std::ignore = field.SetMobBurned(mob.object_id(), info, now);
  }
}

// Each kill's corpse point goes to LP 734, which the client answers
LONEMS_SKILL_EVENT(SkillId::kKanna2SoulBomb, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (level <= 0 || result == nullptr || user.dead() ||
      event.attack_resolved.skill_id == skill.skill_id()) {
    return;
  }
  SoulBombTicket ticket;
  for (const combat::AttackTargetResult& target : result->target_list()) {
    if (target.killed && ticket.count < kMaxSoulBombPoints) {
      ticket.points[ticket.count++] = {.x = target.x, .y = target.y};
    }
  }
  if (ticket.count == 0) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  const SoulBombTicket held = GetSoulBombTicket(user.skill_values());
  const bool live =
      held.expires_millis != 0 && SteadyMillis(now) <= held.expires_millis;
  if (live && held.pending >= kMaxPendingSoulBombs) {
    return;
  }
  ticket.pending = live ? held.pending + 1 : 1;
  ticket.delay = kSoulBombHitDelay;
  ticket.expires_millis = SteadyMillis(now + kSoulBombTicketLifetime);
  StoreSoulBombTicket(user, ticket);
  user.socket().SendPacket(net::packets::user::UserSoulBombAttack(
      ticket.delay, ticket.point_list()));
}

// The CP 107 the LP 734 handler sends, once per ticket and free
LONEMS_ATTACK_GATE(SkillId::kKanna2SoulBomb) {
  SoulBombTicket ticket = GetSoulBombTicket(user.skill_values());
  if (ticket.expires_millis == 0 || ticket.pending == 0 ||
      SteadyMillis(now) > ticket.expires_millis) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "a Soul Bomb with no live LP 734"};
  }
  if (request.type != combat::AttackType::kMagic) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "a Soul Bomb that is not a CP 107"};
  }
  if (request.target_count > kMaxSoulBombPoints) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "a Soul Bomb past mobCount targets"};
  }
  if (--ticket.pending == 0) {
    ticket.expires_millis = 0;
  }
  StoreSoulBombHeader(user, ticket);
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_SKILL_EVENT(SkillId::kKanna2Foxfire, SkillEvent::kMobHitReflected) {
  ReflectFoxfire(user, skill, level, event.mob_hit_reflected);
}

}  // namespace lonems::game::skill
