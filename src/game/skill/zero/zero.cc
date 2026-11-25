#include "game/skill/zero/zero.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/level.h"
#include "game/combat/combat.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/job/zero_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/zero_packet.h"
#include "net/packets/wvs_context/zero_packet.h"
#include "user/combat/user_skills.h"
#include "user/look/user_look.h"
#include "user/social/user_mini_room.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/game_data.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::skill {

namespace {

namespace zi = character::zero_info;
using character::ZeroInfo;

constexpr int32_t kDualCombatPassive =
    SkillIdValue(SkillId::kZeroJrDualCombat282);
constexpr int32_t kTimeGenerator = SkillIdValue(SkillId::kZero3TimeGenerator);
// is_zero_alpha_skill 0xC6D630 / is_zero_beta_skill 0xC6D6A0: id % 1000 / 100
constexpr int32_t kZeroFormDigitModulo = 1000;
constexpr int32_t kZeroFormDigitDivisor = 100;
constexpr int32_t kZeroAlphaDigit = 2;
constexpr int32_t kZeroBetaDigit = 1;
// is_match_skill 0xC6D710 lets this root through for both forms
constexpr int32_t kBothZeroFormsSkillRoot = 9500;
// The ZeroInfo fields a refused CP 309 resends, the ones DoTag changed
constexpr uint16_t kTagResyncFields =
    zi::kIsBeta | zi::kSubHp | zi::kSubMp | zi::kSubMaxHp | zi::kSubMaxMp;
// The standby form's gauges a level up refills
constexpr uint16_t kLevelUpFields =
    zi::kSubHp | zi::kSubMp | zi::kSubMaxHp | zi::kSubMaxMp;
// LP 683s past this many unrelayed ones lose their CP 390
constexpr int64_t kMaxAffectedSplitRelays = 4;

bool IsZeroFormSkill(const int32_t skill_id, const int32_t digit) {
  const int32_t root = GetSkillRoot(skill_id);
  return job::IsZeroJob(root) && !job::IsBeginnerJob(root) &&
         skill_id % kZeroFormDigitModulo / kZeroFormDigitDivisor == digit;
}

int64_t GetValue(const user::User& user, const int32_t skill_id,
                 const size_t index) {
  return user.skills().skill_values().Get(skill_id, index);
}

int64_t TagCooltimeMillis(const wz::SkillEntry& dual_combat) {
  return int64_t{dual_combat.GetLevelData(1).cooltime()} *
         util::kMillisPerSecond;
}

void BroadcastToOthers(const user::User& user, const net::OutPacket& packet,
                       const bool coalesced) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (coalesced) {
    field->user_pool().BroadcastCoalesced(packet, &user);
  } else {
    field->user_pool().Broadcast(packet, &user);
  }
}

void RefuseTag(user::User& user, const std::string_view why) {
  util::LogInfo("[Zero] {} tag refused: {}", user.character_id(), why);
  user.stat().SetZeroInfo(user.character_data().zero_info(), kTagResyncFields);
  user.stat().SendStatChanged(character::cs::kHp);
}

// CharacterData::TagZeroInfo 0x6CDC20, the client's TF only lowering ours
void SwapForm(user::User& user, const int32_t mp, const int32_t sub_mp,
              const uint16_t send_fields) {
  const int64_t now = util::NowSteadyMillis();
  const character::CharacterData& character = user.character_data();
  const character::CharacterStat& stat = character.character_stat();
  const ZeroInfo& current = character.zero_info();
  ZeroInfo next = current;
  next.is_beta = !current.is_beta;
  next.sub_hp = stat.hp;
  next.sub_mp = std::clamp(sub_mp, 0, stat.mp);
  next.sub_max_hp = user.stat().basic_stat().mhp;
  next.sub_max_mp = user.stat().basic_stat().mmp;
  const int32_t hp = current.sub_hp;
  const int32_t time_force = std::clamp(mp, 0, current.sub_mp);
  user.stat().SetZeroInfo(next, send_fields);
  user.stat().RecalcStats();
  user.stat().ApplyClientHpMp(hp, time_force);
  user.skills().SetSkillValue(kDualCombat, kZeroLastTagValue, now);
  user.skills().SetSkillValue(kDualCombatPassive, kZeroLastAssistSentValue, 0);
  BroadcastToOthers(user,
                    net::packets::user::ZeroTag(user.character_id(),
                                                character.MakeAvatarLook()),
                    false);
  if (user.mini_room().mini_room_sn() != 0 && user.field() != nullptr) {
    user.field()->mini_room_pool().UpdateMemoryGameAvatar(user);
  }
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDualCombat1270, SkillEvent::kTag) {
  const int64_t now = util::NowSteadyMillis();
  if (user.dead()) {
    RefuseTag(user, "dead");
    return;
  }
  const int64_t last = GetValue(user, kDualCombat, kZeroLastTagValue);
  const int64_t needed =
      TagCooltimeMillis(skill) - constants::kZeroTagCooltimeSlack.count();
  if (last != 0 && now - last < needed) {
    util::LogInfo("[Zero] {} tag {} ms after the last, inside its cooltime",
                  user.character_id(), now - last);
  }
  SwapForm(user, event.tag.mp, event.tag.sub_mp, 0);
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDualCombat1270,
                   SkillEvent::kZeroLastAssist) {
  if (GetValue(user, kDualCombat, kZeroLastTagValue) == 0 ||
      GetValue(user, kDualCombatPassive, kZeroLastAssistSentValue) != 0) {
    util::LogInfo("[Zero] {} last assist refused: once per tag",
                  user.character_id());
    return;
  }
  user.skills().SetSkillValue(kDualCombatPassive, kZeroLastAssistSentValue, 1);
  BroadcastToOthers(
      user, net::packets::user::ZeroLastAssistState(user.character_id()), true);
}

// get_zero_share_flag_from_bodypart 0x6A0540: bit n of zero part 1500 + n
LONEMS_SKILL_EVENT(SkillId::kZeroJrDualCombat1270,
                   SkillEvent::kZeroShareCashPart) {
  const SkillEventData::ZeroShareCashPart& request = event.zero_share_cash_part;
  const character::CharacterData& character = user.character_data();
  const auto refuse = [&](const std::string_view why) {
    util::LogInfo("[Zero] {} cash part {} link refused: {}",
                  user.character_id(), request.body_part, why);
    user.stat().SetZeroInfo(character.zero_info(), zi::kLinkCashPart);
  };
  const auto& parts = inventory::kZeroPartBodyParts;
  const auto* const found = std::ranges::find(
      parts, request.body_part,
      [](const int16_t part) { return static_cast<uint32_t>(part); });
  if (found == parts.end()) {
    refuse("not a zero part");
    return;
  }
  const auto cash_position = static_cast<int16_t>(
      -(inventory::kCashEquipOffset + static_cast<int16_t>(*found)));
  if (request.link && character.inventory(inventory::InventoryType::kEquip)
                              .Find(cash_position) == nullptr) {
    refuse("no Alpha cash item there");
    return;
  }
  const uint32_t bit = 1U << static_cast<uint32_t>(found - parts.begin());
  ZeroInfo next = character.zero_info();
  next.zero_link_cash_part = request.link ? next.zero_link_cash_part | bit
                                          : next.zero_link_cash_part & ~bit;
  user.stat().SetZeroInfo(next, zi::kLinkCashPart);
  user.look().BroadcastAvatarModified();
}

// UpdateZeroFPRegen 0x150A6A0: every client tick the server could have seen
void RegenerateTimeForce(user::User& user, const int64_t now) {
  const int64_t last = GetValue(user, kDualCombat, kZeroTimeForceTickValue);
  const int64_t tick = constants::kZeroTimeForceTick.count();
  if (last == 0) {
    user.skills().SetSkillValue(kDualCombat, kZeroTimeForceTickValue,
                                now - tick);
    return;
  }
  const int64_t ticks = (now - last) / tick;
  if (ticks <= 0) {
    return;
  }
  user.skills().SetSkillValue(kDualCombat, kZeroTimeForceTickValue,
                              last + ticks * tick);
  const int64_t regen_r = LearnedX(user, SkillId::kZero3TimeGenerator);
  const int64_t per_tick = constants::kZeroTimeForceBase *
                           (util::kPercent32 + regen_r) / util::kPercent32;
  const int64_t carried =
      GetValue(user, kDualCombat, kZeroTimeForceCarryValue) + ticks * per_tick;
  const int64_t gain = carried / constants::kZeroTimeForceUnit;
  user.skills().SetSkillValue(kDualCombat, kZeroTimeForceCarryValue,
                              carried % constants::kZeroTimeForceUnit);
  if (gain <= 0) {
    return;
  }
  const character::CharacterData& character = user.character_data();
  const character::CharacterStat& stat = character.character_stat();
  if (stat.mp < user.stat().basic_stat().mmp) {
    user.stat().ApplyClientHpMp(stat.hp,
                                util::ClampToInt32(int64_t{stat.mp} + gain));
  }
  const ZeroInfo& current = character.zero_info();
  if (current.sub_mp < current.sub_max_mp) {
    ZeroInfo next = current;
    next.sub_mp = static_cast<int32_t>(std::min<int64_t>(
        current.sub_mp + (gain * constants::kZeroSubTimeForceMultiplier),
        current.sub_max_mp));
    user.stat().SetZeroInfo(next, 0);
  }
}

// The client never regenerates the standby form's HP, only LP 194 moves it
void RegenerateSubHp(user::User& user, const int64_t now) {
  const int64_t last =
      GetValue(user, kDualCombatPassive, kZeroSubHpRegenTickValue);
  const int64_t interval = constants::kZeroSubHpRegenInterval.count();
  if (last == 0) {
    user.skills().SetSkillValue(kDualCombatPassive, kZeroSubHpRegenTickValue,
                                now);
    return;
  }
  if (now - last < interval) {
    return;
  }
  user.skills().SetSkillValue(kDualCombatPassive, kZeroSubHpRegenTickValue,
                              now);
  const ZeroInfo& current = user.character_data().zero_info();
  if (current.sub_hp >= current.sub_max_hp) {
    return;
  }
  ZeroInfo next = current;
  next.sub_hp = static_cast<int32_t>(std::min<int64_t>(
      int64_t{current.sub_hp} +
          (int64_t{current.sub_max_hp} * constants::kZeroSubHpRegenPercent /
           util::kPercent32),
      current.sub_max_hp));
  user.stat().SetZeroInfo(next, 0);
  user.socket().SendPacket(
      net::packets::wvs_context::ZeroInfoSubHp(next.is_beta, next.sub_hp));
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDualCombat1270, SkillEvent::kFieldTick) {
  if (!IsZeroUser(user) || user.field() == nullptr) {
    return;
  }
  const int64_t now = util::NowSteadyMillis();
  RegenerateTimeForce(user, now);
  if (!user.dead()) {
    RegenerateSubHp(user, now);
  }
}

// SetField makes a new CUserLocal, whose TF carry and tick start at 0
LONEMS_SKILL_EVENT(SkillId::kZeroJrDualCombat1270, SkillEvent::kEnterField) {
  const int64_t now = util::NowSteadyMillis();
  user.skills().SetSkillValue(kDualCombat, kZeroTimeForceTickValue,
                              now - constants::kZeroTimeForceTick.count());
  user.skills().SetSkillValue(kDualCombat, kZeroTimeForceCarryValue, 0);
  user.skills().SetSkillValue(kDualCombatPassive, kZeroSubHpRegenTickValue,
                              now);
}

std::vector<ZeroLockedSkill> BuildZeroLockedSkills() {
  std::vector<ZeroLockedSkill> skills;
  const wz::WzPackage* package = wz::GameData::Get().package("Skill.wz");
  if (package == nullptr) {
    return skills;
  }
  const wz::WzProperty image =
      package->root()[constants::kZeroBeginnerSkillImage]["skill"];
  for (const wz::WzProperty node : image) {
    if (node.GetInt(constants::kZeroLockedSkillKey, 0) == 0) {
      continue;
    }
    const int32_t id = util::ParseInt32(node.name()).value_or(0);
    const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(id);
    if (entry == nullptr || entry->max_level() <= 0) {
      continue;
    }
    skills.push_back({.skill_id = id,
                      .req_level = entry->req_user_level().level,
                      .level = entry->max_level()});
  }
  std::ranges::sort(skills, {}, &ZeroLockedSkill::req_level);
  return skills;
}

// A level up teaches each locked beginner skill whose req level it reached
void GrantZeroLevelSkills(user::User& user, const int32_t level) {
  for (const ZeroLockedSkill& locked : GetZeroLockedSkills()) {
    if (locked.req_level > level ||
        user.skills().GetLearnedSkill(locked.skill_id).level >= locked.level) {
      continue;
    }
    if (!user.skills().TeachSkill(locked.skill_id, locked.level,
                                  std::nullopt)) {
      continue;
    }
    util::LogInfo("[Zero] {} learned {} at level {}", user.character_id(),
                  locked.skill_id, level);
    user.socket().SendPacket(net::packets::user::ZeroLevelUpAlram(
        locked.req_level, locked.skill_id));
  }
}

// The standby form gains the level's max HP and MP too, then both refill
void RefillZeroSubForm(user::User& user) {
  const character::CharacterData& character = user.character_data();
  const character::LevelUpGain gain =
      character::GetLevelUpGain(character.character_stat().job);
  ZeroInfo next = character.zero_info();
  next.sub_max_hp =
      std::min(next.sub_max_hp + gain.max_hp, constants::kMaxHpMp);
  next.sub_max_mp =
      std::min(next.sub_max_mp + gain.max_mp, constants::kMaxHpMp);
  next.sub_hp = next.sub_max_hp;
  next.sub_mp = next.sub_max_mp;
  user.stat().SetZeroInfo(next, kLevelUpFields);
}

LONEMS_JOB_EVENT(JobScope::Race(job::JobRace::kZero), JobEvent::kLevelUp) {
  if (!IsZeroUser(user)) {
    return;
  }
  RefillZeroSubForm(user);
  GrantZeroLevelSkills(user, event.level_up.new_level);
}

}  // namespace

bool IsZeroSkill(const int32_t skill_id) {
  return job::IsZeroJob(GetSkillRoot(skill_id));
}

bool IsZeroAlphaSkill(const int32_t skill_id) {
  return IsZeroFormSkill(skill_id, kZeroAlphaDigit);
}

bool IsZeroBetaSkill(const int32_t skill_id) {
  return IsZeroFormSkill(skill_id, kZeroBetaDigit);
}

bool IsZeroMatchSkill(const bool beta, const int32_t skill_id) {
  const int32_t root = GetSkillRoot(skill_id);
  if (job::IsBeginnerJob(root) ||
      (skill_id > 0 && root == kBothZeroFormsSkillRoot)) {
    return true;
  }
  return (IsZeroAlphaSkill(skill_id) && !beta) ||
         (IsZeroBetaSkill(skill_id) && beta);
}

bool IsZeroBetaMain(const user::User& user) {
  return IsZeroUser(user) && user.character_data().zero_info().is_beta;
}

bool IsZeroMainFormSkill(const user::User& user, const int32_t skill_id) {
  return !IsZeroUser(user) ||
         IsZeroMatchSkill(user.character_data().zero_info().is_beta, skill_id);
}

void RecoverZeroTimeForce(user::User& user, const int32_t level,
                          const int32_t amount) {
  if (!IsZeroUser(user) || amount <= 0 || !std::in_range<uint8_t>(level)) {
    return;
  }
  user.socket().SendPacket(net::packets::user::ZeroCombatRecovery(
      static_cast<uint8_t>(level), amount));
  const int64_t relays =
      GetValue(user, kDualCombatPassive, kZeroAffectedSplitValue);
  std::ignore = user.skills().SetSkillValue(
      kDualCombatPassive, kZeroAffectedSplitValue,
      std::min(relays + 1, kMaxAffectedSplitRelays));
  const character::CharacterData& character = user.character_data();
  const ZeroInfo& current = character.zero_info();
  if (IsZeroMatchSkill(current.is_beta, kTimeGenerator)) {
    const character::CharacterStat& stat = character.character_stat();
    user.stat().ApplyClientHpMp(stat.hp,
                                util::ClampToInt32(int64_t{stat.mp} + amount));
    return;
  }
  ZeroInfo next = current;
  next.sub_mp = static_cast<int32_t>(
      std::min<int64_t>(int64_t{current.sub_mp} + amount, current.sub_max_mp));
  user.stat().SetZeroInfo(next, 0);
}

void RelayZeroAffectedEffect(user::User& user, const int32_t skill_id,
                             const int32_t level) {
  const int64_t relays =
      GetValue(user, kDualCombatPassive, kZeroAffectedSplitValue);
  const stat::LearnedSkill generator =
      user.skills().GetLearnedSkill(kTimeGenerator);
  if (skill_id != kTimeGenerator || relays <= 0 || !generator.learned() ||
      level != generator.level) {
    util::LogInfo("[Zero] {} CP 390 for skill {} level {} refused: no LP 683",
                  user.character_id(), skill_id, level);
    return;
  }
  std::ignore = user.skills().SetSkillValue(
      kDualCombatPassive, kZeroAffectedSplitValue, relays - 1);
  BroadcastToOthers(user,
                    net::packets::user::UserEffectRemoteSkillAffected(
                        user.character_id(), skill_id, level),
                    true);
}

bool IsZeroTagFreeSkill(const user::User& user, const int32_t skill_id) {
  if (!IsZeroUser(user) ||
      (!IsZeroAlphaSkill(skill_id) && !IsZeroBetaSkill(skill_id))) {
    return false;
  }
  const int64_t last = GetValue(user, kDualCombat, kZeroLastTagValue);
  if (last == 0) {
    return false;
  }
  const int64_t since_tag = util::NowSteadyMillis() - last;
  const bool beta = user.character_data().zero_info().is_beta;
  if (!IsZeroMatchSkill(beta, skill_id)) {
    return since_tag <= constants::kZeroTagAssistWindow.count();
  }
  return since_tag <= constants::kZeroTagFreeSkillWindow.count();
}

bool SwapZeroForm(user::User& user) {
  if (!IsZeroUser(user) || user.dead()) {
    return false;
  }
  const character::CharacterData& character = user.character_data();
  SwapForm(user, character.zero_info().sub_mp, character.character_stat().mp,
           kTagResyncFields);
  user.stat().SendStatChanged(character::cs::kHp);
  return true;
}

bool SetZeroSubLook(user::User& user, const uint8_t skin, const int32_t hair,
                    const int32_t face) {
  using character::LookKind;
  if (!IsZeroUser(user) || !character::IsValidLook(LookKind::kSkin, skin) ||
      !character::IsValidLook(LookKind::kHair, hair) ||
      !character::IsValidLook(LookKind::kFace, face)) {
    return false;
  }
  ZeroInfo next = user.character_data().zero_info();
  next.sub_skin = skin;
  next.sub_hair = hair;
  next.sub_face = face;
  user.stat().SetZeroInfo(next, zi::kSubSkin | zi::kSubHair | zi::kSubFace);
  user.look().BroadcastAvatarModified();
  return true;
}

std::span<const ZeroLockedSkill> GetZeroLockedSkills() {
  static const std::vector<ZeroLockedSkill> kSkills = BuildZeroLockedSkills();
  return kSkills;
}

bool IsZeroUser(const user::User& user) {
  return job::IsZeroJob(user.character_data().character_stat().job);
}

}  // namespace lonems::game::skill
