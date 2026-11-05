#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/rng.h"
#include "world/party/party.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// DoActiveSkill_StatChange 0x15477B0 refuses Soul Stone in FIELDTYPE_DOJANG
constexpr int32_t kDojangFieldType = 14;
// SecondaryStat+4140 SoulStone n, read by no client code past its Decode
constexpr int32_t kSoulStoneHeld = 1;
// SoulStone extra 0, never encoded: the caster's level, which sets the revive
constexpr size_t kSoulStoneLevelExtra = 0;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kEvan10BlessingOfTheOnyx) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEMAD, data.emad(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEPDD, data.epdd(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEMDD, data.emdd(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: a prop roll stuns a normal target, 22170051 adds its time
LONEMS_ATTACK_HANDLER(SkillId::kEvan10Blaze) {
  const stat::LearnedSkill persist =
      user.GetLearnedSkill(SkillIdValue(SkillId::kEvan9BlazePersist));
  const int32_t seconds =
      skill.time() + (persist.learned() ? persist.data().time() : 0);
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(seconds)};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

LONEMS_SKILL_USE_GATE(SkillId::kEvan10SoulStone) {
  const field::Field* field = user.field();
  if (field != nullptr &&
      field->field_template().field_type() == kDojangFieldType) {
    return std::string_view("a Dojo field");
  }
  return std::nullopt;
}

// Its text: the caster and random members of the bits, y in all
LONEMS_SKILL_HANDLER(SkillId::kEvan10SoulStone) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  stat::TemporaryStatEntry stone =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSoulStone, kSoulStoneHeld,
                             skill, level, stat::TemporaryStatClock::now());
  stone.extra[kSoulStoneLevelExtra] = level;
  stone.caster_only = true;
  user.SetTemporaryStat(std::span(&stone, 1));
  const auto members = static_cast<size_t>(std::max(data.y() - 1, 0));
  if (members == 0) {
    return;
  }
  std::array<user::User*, world::party::kMaxPartyMembers> found{};
  const size_t count = FindPartySkillTargets(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits), found);
  const size_t picked = std::min(count, members);
  util::Rng* rng = user.field() != nullptr ? user.field()->rng() : nullptr;
  if (rng != nullptr && picked < count) {
    for (size_t index = 0; index < picked; ++index) {
      const auto swap = static_cast<size_t>(rng->NextInt(
          static_cast<int32_t>(index), static_cast<int32_t>(count - 1)));
      std::swap(found[index], found[swap]);
    }
  }
  stone.caster_only = false;
  ShareTemporaryStats(user, skill, level, std::span(found).first(picked),
                      std::span(&stone, 1));
}

// Its text: a holder who dies stands up where it lies with x percent HP
LONEMS_SKILL_EVENT(SkillId::kEvan10SoulStone, SkillEvent::kDeath) {
  const stat::TemporaryStatEntry* stone =
      user.temporary_stats().Get(CharacterTemporaryStat::kSoulStone);
  if (stone == nullptr || stone->reason != skill.skill_id() || !user.dead() ||
      stone->expire <= stat::TemporaryStatClock::now()) {
    return;
  }
  const int32_t stone_level =
      std::clamp(stone->extra[kSoulStoneLevelExtra], 1, skill.max_level());
  user.ResetTemporaryStat(skill.skill_id());
  user.ReviveInPlace(skill.skill_id(), stone_level,
                     skill.GetLevelData(stone_level).x());
  user.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kSoulStoneUse));
}

LONEMS_SKILL_HANDLER(SkillId::kEvan10OnyxWill) {
  const stat::TemporaryStatEntry will =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kOnixDivineProtection,
                             skill.GetLevelData(level).x(), skill, level,
                             stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&will, 1));
}

}  // namespace lonems::game::skill
