#include "game/skill/guild/guild_skill.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/social/guild_constants.h"
#include "game/field/field.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "user/combat/user_skills.h"
#include "user/quest/user_quests.h"
#include "user/social/user_guild.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using net::packets::wvs_context::GuildSkillUseError;
using stat::CharacterTemporaryStat;

// KMST FIELDOPT_MOVELIMIT and FIELDOPT_SUMMONLIMIT, Map.wz fieldLimit bits
constexpr int32_t kFieldOptMoveLimit = 0x1;
constexpr int32_t kFieldOptSummonLimit = 0x4;
// DoActiveGuildSkill 0x1537FB0 reads QuestEx 7906 date and count
constexpr std::string_view kPartyPlayDateKey = "date";
constexpr std::string_view kPartyPlayCountKey = "count";
constexpr int32_t kTwoDigitYear = 100;

// The Flag Race victor buffs: one indie stat each on the caster
std::optional<CharacterTemporaryStat> GetBattleSkillStat(
    const int32_t skill_id) {
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kGuildBossSlayers:
      return CharacterTemporaryStat::kIndieBDR;
    case SkillId::kGuildUndeterred:
      return CharacterTemporaryStat::kIndieIgnoreMobpdpR;
    case SkillId::kGuildForTheGuild:
      return CharacterTemporaryStat::kIndieDamR;
    default:
      return std::nullopt;
  }
}

int32_t GetBattleSkillValue(const CharacterTemporaryStat stat,
                            const wz::SkillLevelData& data) {
  switch (stat) {
    case CharacterTemporaryStat::kIndieBDR:
      return data.indie_bdr();
    case CharacterTemporaryStat::kIndieIgnoreMobpdpR:
      return data.indie_ignore_mobpdp_r();
    default:
      return data.indie_dam_r();
  }
}

// DoActiveGuildSkill formats today as "%02d/%02d/%02d" (yy/mm/dd)
std::string FormatPartyPlayDate(const int64_t now_millis) {
  const std::chrono::year_month_day date{std::chrono::floor<std::chrono::days>(
      std::chrono::sys_time(std::chrono::milliseconds(now_millis)))};
  return std::format(
      "{:02}/{:02}/{:02}", static_cast<int32_t>(date.year()) % kTwoDigitYear,
      static_cast<uint32_t>(date.month()), static_cast<uint32_t>(date.day()));
}

int32_t GetPartyPlayCount(const user::User& user, const int64_t now_millis) {
  const character::CharacterData& character = user.character_data();
  if (character.GetQuestEx(constants::kGuildMorePartyPlayQuest,
                           kPartyPlayDateKey) !=
      FormatPartyPlayDate(now_millis)) {
    return 0;
  }
  return util::ParseInt32(
             character.GetQuestEx(constants::kGuildMorePartyPlayQuest,
                                  kPartyPlayCountKey))
      .value_or(0);
}

bool IsFieldLimited(const field::Field& field, const int32_t option) {
  return field.instance() != nullptr ||
         (field.field_template().field_limit() & option) != 0;
}

bool IsReachableMate(const user::User& user, const user::User* target) {
  return target != nullptr && target != &user && target->field() != nullptr &&
         target->field()->instance() == nullptr &&
         target->guild().guild_membership().guild_id ==
             user.guild().guild_membership().guild_id;
}

}  // namespace

bool IsUsableGuildActiveSkill(const int32_t skill_id) {
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kGuildOnMyWay:
    case SkillId::kGuildISummonThee:
    case SkillId::kGuildGuildMeetUp:
    case SkillId::kGuildGuildMegaphone:
    case SkillId::kGuildMorePartyPlay:
      return true;
    default:
      return GetBattleSkillStat(skill_id).has_value();
  }
}

bool IsGuildMasterOnlySkill(const int32_t skill_id) {
  return skill_id == std::to_underlying(SkillId::kGuildGuildMeetUp) ||
         skill_id == std::to_underlying(SkillId::kGuildGuildMegaphone);
}

std::optional<GuildSkillUseError> CheckGuildActiveSkill(
    const user::User& user, const int32_t skill_id, const user::User* target,
    const std::chrono::steady_clock::time_point now) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const int32_t level = user.guild().guild_membership().GetSkillLevel(skill_id);
  if (!IsUsableGuildActiveSkill(skill_id) || skill == nullptr || level <= 0) {
    return GuildSkillUseError::kCannotUse;
  }
  const field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return GuildSkillUseError::kFieldLimit;
  }
  if (!IsGuildMasterOnlySkill(skill_id) &&
      user.skills().IsSkillCoolingDown(skill_id, now)) {
    return GuildSkillUseError::kCooltime;
  }
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kGuildOnMyWay:
      if (IsFieldLimited(*field, kFieldOptMoveLimit)) {
        return GuildSkillUseError::kFieldLimit;
      }
      if (!IsReachableMate(user, target)) {
        return GuildSkillUseError::kNoTarget;
      }
      return std::nullopt;
    case SkillId::kGuildISummonThee:
      if (IsFieldLimited(*field, kFieldOptSummonLimit)) {
        return GuildSkillUseError::kSummonLimit;
      }
      if (!IsReachableMate(user, target)) {
        return GuildSkillUseError::kNoTarget;
      }
      return std::nullopt;
    case SkillId::kGuildGuildMeetUp:
      if (field->instance() != nullptr ||
          !std::ranges::contains(constants::kGuildMeetUpFields,
                                 field->field_id())) {
        return GuildSkillUseError::kFieldLimit;
      }
      return std::nullopt;
    case SkillId::kGuildMorePartyPlay:
      if (GetPartyPlayCount(user, util::NowUnixMillis()) <
          skill->GetLevelData(level).x()) {
        return GuildSkillUseError::kCannotUse;
      }
      return std::nullopt;
    default:
      return std::nullopt;
  }
}

bool ApplyGuildActiveSkill(user::User& user, const int32_t skill_id,
                           const int32_t level,
                           const std::chrono::steady_clock::time_point now) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr) {
    return false;
  }
  if (IsGuildMasterOnlySkill(skill_id)) {
    return true;
  }
  if (!user.skills().TakeSkillCooltime(*skill, level, now)) {
    return false;
  }
  if (skill_id == std::to_underlying(SkillId::kGuildMorePartyPlay)) {
    const int64_t now_millis = util::NowUnixMillis();
    const int32_t left = std::max(0, GetPartyPlayCount(user, now_millis) -
                                         skill->GetLevelData(level).x());
    user.quests().SetQuestEx(constants::kGuildMorePartyPlayQuest,
                             kPartyPlayCountKey, std::to_string(left));
    return true;
  }
  const std::optional<CharacterTemporaryStat> stat =
      GetBattleSkillStat(skill_id);
  if (!stat) {
    return true;
  }
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      *stat, GetBattleSkillValue(*stat, skill->GetLevelData(level)), *skill,
      level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
  return true;
}

}  // namespace lonems::game::skill
