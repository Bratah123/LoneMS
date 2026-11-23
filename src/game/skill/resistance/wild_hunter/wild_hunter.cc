#include "game/skill/resistance/wild_hunter/wild_hunter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/job/wild_hunter_constants.h"
#include "game/constants/skill/bonus_attack_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using character::WildHunterInfo;
using stat::CharacterTemporaryStat;

constexpr int32_t kRidingSkillBase =
    SkillIdValue(SkillId::kWildHunterJaguarManagement);
// GW_WildHunterInfo::GetRidingItem 0x1530D20 dword_1BEBE28 by riding type
constexpr std::array<int32_t, constants::kLastJaguarRidingType + 1>
    kJaguarVehicles = {0,       1932015, 1932030, 1932031, 1932032,
                       1932033, 1932036, 1932100, 1932149, 1932215};
// CUIJaguarManagement::OnCreate 0x102EDA0 formats the type as the key
constexpr std::array<std::string_view, constants::kLastJaguarRidingType + 1>
    kOwnedJaguarKeys = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
constexpr std::string_view kOwnedJaguarValue = "1";

// set_wildhunter_jaguar_passive 0xD06AC0 flags of the special jaguars
struct SpecialJaguar {
  uint8_t riding_type = 0;
  int32_t flag = 0;
};
constexpr std::array kSpecialJaguars = {
    SpecialJaguar{.riding_type = 6, .flag = 1},
    SpecialJaguar{.riding_type = 7, .flag = 2},
    SpecialJaguar{.riding_type = 8, .flag = 2},
    SpecialJaguar{.riding_type = 9, .flag = 4}};
// set_wildhunter_jaguar_passive 0xD06AC0 reads JaguarCount n >> 8 as flags
constexpr int32_t kJaguarCountFlagShift = 8;
// 0xD06AC0 reads 33000038's level 1 data for the special jaguar flags
constexpr int32_t kJaguarBonusSkillLevel = 1;

constexpr std::array kJaguarAttackSkills = {
    SkillId::kWildHunterSwipe1016, SkillId::kWildHunter2DashNSlash1115,
    SkillId::kWildHunter3SonicRoar1015, SkillId::kWildHunter4JaguarSoul,
    SkillId::kWildHunter4JaguarRampage1255};
// TryDoingJaguarSkill 0xD5E630 nAction of each attack, in that order
constexpr std::array<uint8_t, kJaguarAttackSkills.size()> kJaguarAttackActions =
    {8, 10, 11, 12, 13};
// is_jaguar_skill 0xC6E940: the attacks and Wild Lure, which sends no CP 503
constexpr std::array kJaguarSkills = {SkillId::kWildHunterSwipe1016,
                                      SkillId::kWildHunterWildLure,
                                      SkillId::kWildHunter2DashNSlash1115,
                                      SkillId::kWildHunter3SonicRoar1015,
                                      SkillId::kWildHunter4JaguarSoul,
                                      SkillId::kWildHunter4JaguarRampage1255};
// The jaguar skills whose hits stun at subProp for time (mes stun)
constexpr std::array kJaguarStunSkills = {SkillId::kWildHunter2DashNSlash1115,
                                          SkillId::kWildHunter4JaguarSoul};

// The LP 720 window: SkillValues of 33001007
constexpr SkillId kJaguarTicketSkill = SkillId::kWildHunterSummonJaguar1007;
constexpr size_t kTicketSkillValue = 0;
constexpr size_t kTicketDeadlineValue = 1;
// The mount's wait for CP 506: SkillValues of 33001001
constexpr size_t kMountDeadlineValue = 0;
// How long the server waits for the client's CP 506 after a mount
constexpr std::chrono::milliseconds kMountUnsummonWindow{1000};

// DoActiveSkill 0x154DAC5: Wild Hunter skills that pass while riding
constexpr auto kRidingAllowList = std::to_array<SkillId>({
    SkillId::kWildHunterJaguarRider,
    SkillId::kWildHunterGraviboots,
    SkillId::kWildHunterDoubleShot1205,
    SkillId::kWildHunter2FinalAttack,
    SkillId::kWildHunter2SoulArrowCrossbow,
    SkillId::kWildHunter2CallOfTheWild,
    SkillId::kWildHunter2CrossbowBooster,
    SkillId::kWildHunter2TripleShot1213,
    SkillId::kWildHunter2DashNSlash1215,
    SkillId::kWildHunter3FelineBerserk,
    SkillId::kWildHunter3WhiteHeatRush,
    SkillId::kWildHunter3Backstep,
    SkillId::kWildHunter3HuntingAssistantUnit,
    SkillId::kWildHunter3EnduringFire1212,
    SkillId::kWildHunter4AdvancedFinalAttack,
    SkillId::kWildHunter4SharpEyes,
    SkillId::kWildHunter4MapleWarrior,
    SkillId::kWildHunter4HeroWill,
    SkillId::kWildHunter4ExtendedMagazine,
    SkillId::kWildHunter4DrillSalvo,
    SkillId::kWildHunter4ForLiberty,
    SkillId::kWildHunter4SilentRampage,
    SkillId::kWildHunter4ExplodingArrows1155,
    SkillId::kWildHunter4WildArrowBlast1214,
    SkillId::kWildHunter4JaguarRampage1255,
});
static_assert(std::ranges::is_sorted(kRidingAllowList));
// get_wildhunter_change_skill 0x120A650 twins, sent only while riding
constexpr auto kRiderOnlySkills = std::to_array<SkillId>({
    SkillId::kWildHunterGraviboots,
    SkillId::kWildHunterDoubleShot1205,
    SkillId::kWildHunter2TripleShot1213,
    SkillId::kWildHunter2DashNSlash1215,
    SkillId::kWildHunter3EnduringFire1212,
    SkillId::kWildHunter4ExplodingArrows1155,
    SkillId::kWildHunter4WildArrowBlast1214,
});
static_assert(std::ranges::is_sorted(kRiderOnlySkills));

// Skill roots of the Wild Hunter jobs
constexpr int32_t kWildHunterJobDivisor = 100;
constexpr int32_t kWildHunterJobBranch = 33;
constexpr int32_t kSkillRootDivisor = 10000;

// is_not_capturable_mob 0x63CEE0, the Tamable Jaguars excepted
constexpr int32_t kMobCategoryDivisor = 100000;
constexpr int32_t kFirstUncapturableCategory = 90;
constexpr int32_t kLastUncapturableCategory = 95;
constexpr int32_t kUncapturableCategory97 = 97;
constexpr int32_t kMobGroupDivisor = 10000;
constexpr int32_t kUncapturableGroup = 999;

// CUser::OnEffect 0x14659E0 case 1, 30001061 tail
enum class CaptureResult : uint8_t {
  kCaptured = 0,
  kHpTooHigh = 1,
  kNotCapturable = 2,
};

[[nodiscard]] bool IsWildHunterJob(const int32_t job) {
  return job / kWildHunterJobDivisor == kWildHunterJobBranch;
}

[[nodiscard]] bool IsNotWildHunterJob(const int32_t job) {
  return !IsWildHunterJob(job);
}

[[nodiscard]] const WildHunterInfo& Info(const user::User& user) {
  return user.character_data().ex().wild_hunter_info;
}

[[nodiscard]] WildHunterInfo& MutableInfo(user::User& user) {
  return user.mutable_character_data().mutable_ex().wild_hunter_info;
}

[[nodiscard]] bool IsJaguarRidingType(const uint8_t riding_type) {
  return riding_type >= constants::kFirstJaguarRidingType &&
         riding_type <= constants::kLastJaguarRidingType;
}

[[nodiscard]] bool HasQuestExJaguar(const user::User& user,
                                    const uint8_t riding_type) {
  const std::optional<int32_t> value =
      util::ParseInt32(user.character_data().GetQuestEx(
          constants::kOwnedJaguarQuest, kOwnedJaguarKeys[riding_type]));
  return value.has_value() && *value != 0;
}

[[nodiscard]] int32_t OwnedJaguarCount(const user::User& user) {
  int32_t count = 0;
  for (uint8_t type = constants::kFirstJaguarRidingType;
       type <= constants::kLastJaguarRidingType; ++type) {
    count += OwnsJaguar(user, type) ? 1 : 0;
  }
  return count;
}

[[nodiscard]] int32_t OwnedJaguarFlags(const user::User& user) {
  int32_t flags = 0;
  for (const SpecialJaguar& special : kSpecialJaguars) {
    flags |= OwnsJaguar(user, special.riding_type) ? special.flag : 0;
  }
  return flags;
}

[[nodiscard]] std::array<uint32_t*, constants::kCapturedMobSlots> CapturedMobs(
    WildHunterInfo& info) {
  return {&info.captured_mob1, &info.captured_mob2, &info.captured_mob3,
          &info.captured_mob4, &info.captured_mob5};
}

// GW_WildHunterInfo::CheckOverlapMob 0x1530390
[[nodiscard]] bool CheckOverlapMob(const WildHunterInfo& info,
                                   const int32_t template_id) {
  const std::array slots = {info.captured_mob1, info.captured_mob2,
                            info.captured_mob3, info.captured_mob4,
                            info.captured_mob5};
  return template_id != 0 &&
         std::ranges::contains(slots, static_cast<uint32_t>(template_id));
}

[[nodiscard]] bool IsJaguarMob(const int32_t template_id) {
  return template_id >= constants::kFirstJaguarMob &&
         template_id <= constants::kLastJaguarMob;
}

// is_not_capturable_mob 0x63CEE0
[[nodiscard]] bool IsNotCapturableMob(const int32_t template_id) {
  if (IsJaguarMob(template_id)) {
    return false;
  }
  const int32_t category = template_id / kMobCategoryDivisor;
  return (category >= kFirstUncapturableCategory &&
          category <= kLastUncapturableCategory) ||
         category == kUncapturableCategory97 ||
         template_id / kMobGroupDivisor == kUncapturableGroup;
}

void RepairRidingType(user::User& user) {
  if (IsJaguarRidingType(Info(user).riding_type)) {
    return;
  }
  for (uint8_t type = constants::kFirstJaguarRidingType;
       type <= constants::kLastJaguarRidingType; ++type) {
    if (HasQuestExJaguar(user, type)) {
      MutableInfo(user).riding_type = type;
      user.MarkDirty();
      SendWildHunterInfo(user);
      return;
    }
  }
}

void SetRideVehicle(user::User& user, const int32_t vehicle) {
  // A two-state term of 0 is NoExpire: RideVehicle stays until reset
  constexpr int32_t kRideVehicleNoExpire = 0;
  const stat::TemporaryStatEntry ride = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kRideVehicle, vehicle,
      SkillIdValue(SkillId::kWildHunterJaguarRider), kRideVehicleNoExpire,
      stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&ride, 1));
}

[[nodiscard]] const summoned::Summoned* FindJaguar(const user::User& user) {
  const int32_t riding_skill = GetRidingSkill(Info(user));
  return riding_skill != 0 ? user.summoned().FindSummoned(riding_skill)
                           : nullptr;
}

enum class JaguarSummon : uint8_t {
  kNone,
  // JaguarSummoned with the riding type's summon in the field
  kOut,
  // JaguarSummoned with no summon: a move took it, kEnterField restores it
  kAway,
  // The riding type's summon with no JaguarSummoned
  kLoose,
};

// Read from JaguarSummoned, RideVehicle and the summon, which hold it
struct JaguarPhase {
  JaguarSummon summon = JaguarSummon::kNone;
  bool riding = false;

  // CUser::IsJaguarSummoned 0xC142E0
  [[nodiscard]] bool summoned() const {
    return summon == JaguarSummon::kOut || summon == JaguarSummon::kAway;
  }
};

[[nodiscard]] JaguarPhase GetJaguarPhase(const user::User& user) {
  const bool summoned = IsJaguarSummoned(user);
  const bool out = FindJaguar(user) != nullptr;
  JaguarPhase phase{.riding = IsRidingWildHunterJaguar(user)};
  if (summoned) {
    phase.summon = out ? JaguarSummon::kOut : JaguarSummon::kAway;
  } else if (out) {
    phase.summon = JaguarSummon::kLoose;
  }
  return phase;
}

void Dismount(user::User& user) {
  if (GetJaguarPhase(user).riding) {
    user.buffs().ResetTemporaryStat(
        SkillIdValue(SkillId::kWildHunterJaguarRider));
  }
  user.skills().ClearSkillValues(SkillIdValue(SkillId::kWildHunterJaguarRider));
}

void RemoveJaguar(user::User& user) {
  for (int32_t skill_id = SkillIdValue(SkillId::kWildHunterSummonJaguar1007);
       skill_id <= SkillIdValue(SkillId::kWildHunterSummonJaguar1015);
       ++skill_id) {
    std::ignore = user.summoned().RemoveSummoned(
        skill_id, summoned::SummonedLeaveType::kDefault);
  }
}

[[nodiscard]] std::optional<std::string_view> CheckJaguarCast(
    const user::User& user, const wz::SkillEntry& skill) {
  const int32_t riding_skill = GetRidingSkill(Info(user));
  if (riding_skill == 0) {
    return "no jaguar captured";
  }
  if (skill.skill_id() != riding_skill) {
    return "not the jaguar of the riding type";
  }
  if (GetJaguarPhase(user).summoned()) {
    return "a jaguar is out already";
  }
  return std::nullopt;
}

// DoActiveSkill_Summon 0x1553DB6 dismounts after a summon while riding
void OnJaguarSummoned(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  if (user.summoned().FindSummoned(skill.skill_id()) == nullptr) {
    return;
  }
  Dismount(user);
  stat::TemporaryStatEntry summoned =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kJaguarSummoned,
                             skill.GetLevelData(level).critical_damage_min()
                                 << constants::kJaguarSummonedCritShift,
                             skill, level, stat::TemporaryStatClock::now());
  summoned.expire = stat::TemporaryStatClock::time_point::max();
  user.buffs().SetTemporaryStat(std::span(&summoned, 1));
}

// Off a field (a channel or shop move) CTS 374 stays to summon it back
void OnJaguarRemoved(user::User& user, const int32_t summoned_skill_id) {
  if (user.field() != nullptr) {
    user.buffs().ResetTemporaryStat(summoned_skill_id);
  }
  ClearJaguarTickets(user);
}

// The jaguar a channel or shop move took away, at the user's spot
void RestoreJaguar(user::User& user) {
  const stat::TemporaryStatEntry* summoned = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kJaguarSummoned);
  if (summoned == nullptr || user.field() == nullptr) {
    return;
  }
  const int32_t skill_id = summoned->reason;
  if (user.summoned().FindSummoned(skill_id) != nullptr) {
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const stat::LearnedSkill learned = user.skills().GetLearnedSkill(skill_id);
  const user::FieldPosition& at = user.position();
  SkillUseRequest request;
  request.skill_id = skill_id;
  request.summon = summoned::SummonedSkillUse{
      .position = {.x = at.x,
                   .y = at.y,
                   .foothold = at.foothold,
                   .left = (at.move_action & 1) != 0},
      .unknown_vec_ctrl = 0,
      .target_mob_id = 0};
  if (skill == nullptr || skill_id != GetRidingSkill(Info(user)) ||
      !learned.learned() ||
      user.summoned().CreateSummoned(*skill, learned.level, request) ==
          nullptr) {
    util::LogInfo("[WildHunter] {} jaguar {} not summoned back",
                  user.character_id(), skill_id);
    user.buffs().ResetTemporaryStat(skill_id);
    return;
  }
  util::LogDebug("[WildHunter] {} jaguar {} summoned back", user.character_id(),
                 skill_id);
}

[[nodiscard]] std::optional<std::string_view> CheckJaguarSkill(
    const user::User& user) {
  const JaguarPhase phase = GetJaguarPhase(user);
  if (phase.riding) {
    return "a jaguar skill while riding";
  }
  if (phase.summon != JaguarSummon::kOut) {
    return "no jaguar out";
  }
  return std::nullopt;
}

void OpenJaguarSkillTicket(user::User& user, const int32_t jaguar_skill) {
  const int32_t ticket = SkillIdValue(kJaguarTicketSkill);
  std::ignore =
      user.skills().SetSkillValue(ticket, kTicketSkillValue, jaguar_skill);
  std::ignore = user.skills().SetSkillValue(
      ticket, kTicketDeadlineValue,
      util::NowSteadyMillis() + constants::kJaguarSkillTicketWindow.count());
  user.socket().SendPacket(net::packets::user::JaguarSkill(jaguar_skill));
}

// CSummoned::JaguarProvoke 0xD5FA30 sends no CP 503: the server taunts here
void ProvokeMobs(user::User& user, const wz::SkillEntry& skill,
                 const int32_t level, const SkillUseRequest& request) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = user.position().x, .y = user.position().y},
      request.facing_left);
  if (!rect) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const auto term = std::chrono::seconds(std::max(data.time(), 0));
  std::array<uint32_t, kMaxSkillTargetMobs> provoked{};
  size_t count = 0;
  const size_t cap =
      std::min<size_t>(provoked.size(), std::max(data.mob_count(), 0));
  for (const mob::Mob& mob : field->mob_pool().mobs()) {
    if (count == cap) {
      break;
    }
    if (!mob.dead() && rect->ContainsMob(mob)) {
      provoked[count++] = mob.object_id();
    }
  }
  for (const uint32_t mob_id : std::span(provoked).first(count)) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr) {
      continue;
    }
    const auto lasts = mob->IsBossMob() ? term / 2 : term;
    const mob::MobTemporaryStatEntry provoke{
        .stat = mob::MobStatFlag::kJaguarProvoke,
        .value = 1,
        .reason = skill.skill_id(),
        .expire = now + lasts};
    std::ignore =
        field->SetMobTemporaryStat(mob_id, std::span(&provoke, 1), now);
  }
}

[[nodiscard]] std::optional<std::string_view> CheckJaguarAttackTicket(
    user::User& user, const summoned::SummonedAttackRequest& request) {
  const int32_t ticket = SkillIdValue(kJaguarTicketSkill);
  const SkillValues& values = user.skills().skill_values();
  if (!values.Has(ticket) ||
      values.Get(ticket, kTicketSkillValue) != request.skill_id) {
    return "no LP 720 for this jaguar skill";
  }
  const auto index = static_cast<size_t>(std::ranges::distance(
      kJaguarAttackSkills.begin(),
      std::ranges::find(kJaguarAttackSkills,
                        static_cast<SkillId>(request.skill_id))));
  if (index == kJaguarAttackSkills.size() ||
      kJaguarAttackActions[index] != request.action) {
    return "an action not the jaguar skill's";
  }
  const bool open =
      util::NowSteadyMillis() <= values.Get(ticket, kTicketDeadlineValue);
  user.skills().ClearSkillValues(ticket);
  if (!open) {
    return "its LP 720 window ended";
  }
  return std::nullopt;
}

// Another Bite: a stack per rolled hit, LP 723 on the mobs that reach x
void StackAnotherBite(user::User& user, const summoned::Summoned& jaguar,
                      const combat::AttackResult& result, const int32_t prop) {
  field::Field* field = user.field();
  const wz::SkillEntry* summon =
      wz::SkillInfo::Get().GetSkill(jaguar.skill_id());
  if (field == nullptr || summon == nullptr) {
    return;
  }
  const wz::SkillLevelData data = summon->GetLevelData(jaguar.skill_level());
  const int32_t max_stacks = std::max(data.x(), 1);
  const field::FieldClock::time_point now = field::FieldClock::now();
  const auto term = std::chrono::seconds(std::max(data.time(), 0));
  std::array<uint32_t, constants::kMaxBonusAttackMobs> bitten{};
  size_t bitten_count = 0;
  ForEachLiveHitMob(
      *field, result, HitDamage::kDamaged,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        if (!RollSkillProp(*field, prop)) {
          return;
        }
        const mob::MobTemporaryStatEntry* current =
            mob.GetTemporaryStat(mob::MobStatFlag::kJaguarBleeding);
        const int32_t stacks =
            std::min((current != nullptr ? current->value : 0) + 1, max_stacks);
        const mob::MobTemporaryStatEntry bleeding{
            .stat = mob::MobStatFlag::kJaguarBleeding,
            .value = stacks,
            .reason = SkillIdValue(kJaguarTicketSkill),
            .expire = now + term};
        std::ignore = field->SetMobTemporaryStat(target.mob_id,
                                                 std::span(&bleeding, 1), now);
        if (stacks == max_stacks && bitten_count < bitten.size()) {
          bitten[bitten_count++] = target.mob_id;
        }
      });
  if (bitten_count == 0) {
    return;
  }
  mob::MobStatFlags bleeding_flag;
  bleeding_flag.Set(mob::MobStatFlag::kJaguarBleeding);
  for (const uint32_t mob_id : std::span(bitten).first(bitten_count)) {
    std::ignore = field->ResetMobTemporaryStat(mob_id, bleeding_flag, now);
  }
  const stat::LearnedSkill bite = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kWildHunterAnotherBite));
  const wz::SkillEntry* bite_entry = wz::SkillInfo::Get().GetSkill(
      SkillIdValue(SkillId::kWildHunterAnotherBite));
  if (bite_entry == nullptr) {
    return;
  }
  const int32_t attack_count =
      bite.learned() ? bite.data().y()
                     : bite_entry->GetLevelData(kJaguarBonusSkillLevel).y();
  user.combat().RequestBonusAttack(
      SkillIdValue(SkillId::kWildHunterAnotherBite),
      std::span(bitten).first(bitten_count), attack_count,
      std::chrono::steady_clock::now());
}

void OnJaguarAttack(user::User& user, const summoned::Summoned& summoned,
                    const summoned::SummonedAttackRequest& request,
                    const wz::SkillLevelData& data,
                    const combat::AttackResult& result) {
  if (std::ranges::contains(kJaguarStunSkills,
                            static_cast<SkillId>(request.skill_id))) {
    const mob::MobTemporaryStatEntry stun{
        .stat = mob::MobStatFlag::kStun,
        .value = 1,
        .reason = request.skill_id,
        .expire = field::FieldClock::now() +
                  std::chrono::seconds(std::max(data.time(), 0))};
    SetHitMobStatus(
        user, result, std::span(&stun, 1), data.sub_prop(),
        request.skill_id == SkillIdValue(SkillId::kWildHunter4JaguarSoul));
  }
  StackAnotherBite(user, summoned, result, data.prop());
}

std::optional<std::string_view> JaguarAttackGate(
    user::User& user, [[maybe_unused]] const summoned::Summoned& summoned,
    const summoned::SummonedAttackRequest& request,
    [[maybe_unused]] const summoned::SummonedClock::time_point now) {
  return CheckJaguarAttackTicket(user, request);
}

std::optional<std::string_view> JaguarCastGate(
    const user::User& user, const wz::SkillEntry& skill,
    [[maybe_unused]] const int32_t level,
    [[maybe_unused]] const SkillUseRequest& request) {
  return CheckJaguarCast(user, skill);
}

void JaguarCastHandler(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level,
                       [[maybe_unused]] const SkillUseRequest& request) {
  OnJaguarSummoned(user, skill, level);
}

void JaguarRemovedHook(user::User& user,
                       [[maybe_unused]] const wz::SkillEntry& skill,
                       [[maybe_unused]] const int32_t level,
                       SkillEventData& event) {
  OnJaguarRemoved(user, event.subject_skill_id);
}

std::optional<std::string_view> JaguarSkillGate(
    const user::User& user, [[maybe_unused]] const wz::SkillEntry& skill,
    [[maybe_unused]] const int32_t level,
    [[maybe_unused]] const SkillUseRequest& request) {
  return CheckJaguarSkill(user);
}

void JaguarSkillHandler(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level, const SkillUseRequest& request) {
  if (skill.skill_id() == SkillIdValue(SkillId::kWildHunterWildLure)) {
    ProvokeMobs(user, skill, level, request);
    return;
  }
  if (skill.skill_id() ==
      SkillIdValue(SkillId::kWildHunter4JaguarRampage1255)) {
    ShareRampageCooltime(user, skill.skill_id());
  }
  OpenJaguarSkillTicket(user, skill.skill_id());
}

[[maybe_unused]] const bool kJaguarRegistered = [] {
  for (int32_t skill_id = SkillIdValue(SkillId::kWildHunterSummonJaguar1007);
       skill_id <= SkillIdValue(SkillId::kWildHunterSummonJaguar1015);
       ++skill_id) {
    // CSummoned::Init 0xD5FE80: move 10 runs TryDoingAttackJaguar
    summoned::RegisterSummonedType(
        skill_id, summoned::SummonedType{
                      .move_ability = summoned::MoveAbility::kJaguar,
                      .assist_type = summoned::AssistType::kAttackJaguar});
    summoned::RegisterSummonedNoTerm(skill_id);
    RegisterSkillUseGate(skill_id, &JaguarCastGate);
    RegisterSkillHandler(skill_id, &JaguarCastHandler);
    RegisterSkillEvent(skill_id, SkillEvent::kSummonedRemoved,
                       &JaguarRemovedHook);
    summoned::RegisterSummonedAttackHandler(skill_id, skill_id,
                                            &OnJaguarAttack);
    for (const SkillId attack : kJaguarAttackSkills) {
      summoned::RegisterSummonedAttackGate(skill_id, SkillIdValue(attack),
                                           &JaguarAttackGate);
      summoned::RegisterSummonedAttackHandler(skill_id, SkillIdValue(attack),
                                              &OnJaguarAttack);
    }
  }
  for (const SkillId jaguar_skill : kJaguarSkills) {
    RegisterSkillUseGate(SkillIdValue(jaguar_skill), &JaguarSkillGate);
    RegisterSkillHandler(SkillIdValue(jaguar_skill), &JaguarSkillHandler);
  }
  return true;
}();

[[nodiscard]] bool IsWildHunterSkill(const int32_t skill_id) {
  return skill_id / kSkillRootDivisor / kWildHunterJobDivisor ==
         kWildHunterJobBranch;
}

}  // namespace

int32_t GetRidingSkill(const WildHunterInfo& info) {
  return IsJaguarRidingType(info.riding_type)
             ? kRidingSkillBase + info.riding_type
             : 0;
}

int32_t GetRidingItem(const WildHunterInfo& info) {
  return IsJaguarRidingType(info.riding_type)
             ? kJaguarVehicles[info.riding_type]
             : 0;
}

bool IsJaguarSkill(const int32_t skill_id) {
  return std::ranges::contains(kJaguarSkills, static_cast<SkillId>(skill_id));
}

bool IsJaguarSummoned(const user::User& user) {
  return user.buffs().temporary_stats().GetValue(
             CharacterTemporaryStat::kJaguarSummoned) != 0;
}

bool IsRidingWildHunterJaguar(const user::User& user) {
  const int32_t vehicle = user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kRideVehicle);
  return vehicle != 0 &&
         std::ranges::contains(std::span(kJaguarVehicles).subspan(1), vehicle);
}

bool OwnsJaguar(const user::User& user, const uint8_t riding_type) {
  return IsJaguarRidingType(riding_type) &&
         (HasQuestExJaguar(user, riding_type) ||
          Info(user).riding_type == riding_type);
}

void SyncJaguarCount(user::User& user) {
  const int32_t reason = SkillIdValue(SkillId::kWildHunterSummonJaguar38);
  const int32_t count = OwnedJaguarCount(user);
  const stat::TemporaryStatEntry* current =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kJaguarCount);
  if (!IsWildHunterJob(JobOf(user)) || count == 0) {
    if (current != nullptr) {
      user.buffs().ResetTemporaryStat(current->reason);
    }
    return;
  }
  const int32_t value = std::min(count, constants::kMaxJaguarCount) |
                        (OwnedJaguarFlags(user) << kJaguarCountFlagShift);
  if (current != nullptr && current->value == value) {
    return;
  }
  const wz::SkillEntry* bonus = wz::SkillInfo::Get().GetSkill(reason);
  if (bonus == nullptr) {
    return;
  }
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kJaguarCount, value, *bonus,
      kJaguarBonusSkillLevel, stat::TemporaryStatClock::now());
  entry.expire = stat::TemporaryStatClock::time_point::max();
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void SendWildHunterInfo(const user::User& user) {
  user.socket().SendPacket(
      net::packets::wvs_context::WildHunterInfo(Info(user)));
}

void OnJaguarChangeRequest(user::User& user, const int32_t from,
                           const int32_t to) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[WildHunter] {} jaguar change {} -> {} refused: {}",
                  user.character_id(), from, to, reason);
  };
  if (!IsWildHunterJob(JobOf(user))) {
    refuse("not a Wild Hunter");
    return;
  }
  if (to < 0 || to >= int32_t{constants::kLastJaguarRidingType}) {
    refuse("no such jaguar");
    return;
  }
  const auto type = static_cast<uint8_t>(to + 1);
  if (type == Info(user).riding_type) {
    refuse("the jaguar already chosen");
    return;
  }
  if (GetJaguarPhase(user).summoned()) {
    refuse("a jaguar is out");
    return;
  }
  if (!OwnsJaguar(user, type)) {
    refuse("a jaguar not captured");
    return;
  }
  MutableInfo(user).riding_type = type;
  user.MarkDirty();
  SendWildHunterInfo(user);
  SyncJaguarCount(user);
  if (GetJaguarPhase(user).riding) {
    SetRideVehicle(user, GetRidingItem(Info(user)));
  }
}

bool GiveJaguar(user::User& user, const uint8_t riding_type) {
  if (!IsJaguarRidingType(riding_type)) {
    return false;
  }
  if (!HasQuestExJaguar(user, riding_type)) {
    user.quests().SetQuestEx(constants::kOwnedJaguarQuest,
                             kOwnedJaguarKeys[riding_type], kOwnedJaguarValue);
  }
  if (!IsJaguarRidingType(Info(user).riding_type)) {
    MutableInfo(user).riding_type = riding_type;
    user.MarkDirty();
    SendWildHunterInfo(user);
  }
  SyncJaguarCount(user);
  return true;
}

void ClearJaguarTickets(user::User& user) {
  user.skills().ClearSkillValues(SkillIdValue(kJaguarTicketSkill));
  user.combat().ClearBonusAttack();
}

void ShareRampageCooltime(user::User& user, const int32_t used_skill_id) {
  const int32_t arrows = SkillIdValue(SkillId::kWildHunter4ExplodingArrows1155);
  const int32_t twin =
      used_skill_id == arrows
          ? SkillIdValue(SkillId::kWildHunter4JaguarRampage1255)
          : arrows;
  const auto now = std::chrono::steady_clock::now();
  const auto left = std::chrono::ceil<std::chrono::seconds>(
      user.skills().SkillCooltimeLeft(used_skill_id, now));
  if (left.count() > 0) {
    user.skills().SetSkillCooltime(twin, static_cast<int32_t>(left.count()),
                                   now);
  }
}

std::optional<std::string_view> CheckHuntingAreaCast(
    const user::User& user, const wz::SkillEntry& skill,
    const SkillUseRequest& request) {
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

void PlaceHuntingArea(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level, const SkillUseRequest& request) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> earlier =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*earlier, false, field->user_pool());
  }
  std::ignore = pool.CreateSkillArea(
      user.character_id(), skill, level, *request.point, request.facing_left,
      field::GetAffectedAreaPhase(skill.skill_id(), skill.GetLevelData(level)),
      field::AffectedAreaClock::now(), field->user_pool());
}

LONEMS_JOB_EVENT(JobScope::Predicate(&IsWildHunterJob), JobEvent::kEnterField) {
  RepairRidingType(user);
  SyncJaguarCount(user);
  RestoreJaguar(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(&IsWildHunterJob), JobEvent::kJobChanged) {
  RepairRidingType(user);
  SyncJaguarCount(user);
  SendWildHunterInfo(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(&IsNotWildHunterJob),
                 JobEvent::kJobChanged) {
  SyncJaguarCount(user);
}

// is_wildhunter_riding rules of CUserLocal::DoActiveSkill 0x154B2B0
LONEMS_JOB_SKILL_GATE(JobScope::Predicate(&IsWildHunterJob)) {
  const bool riding_jaguar = GetJaguarPhase(user).riding;
  const SkillId id = static_cast<SkillId>(skill_id);
  if (std::ranges::binary_search(kRiderOnlySkills, id) && !riding_jaguar) {
    return "a rider skill while not riding the jaguar";
  }
  if (id == SkillId::kWildHunter3WhiteHeatRush && !riding_jaguar) {
    return "White Heat Rush unmounted";
  }
  if (!IsWildHunterSkill(skill_id) ||
      summoned::IsWildHunterSummonJaguar(skill_id)) {
    return std::nullopt;
  }
  if (riding_jaguar && !std::ranges::binary_search(kRidingAllowList, id)) {
    return "not on the jaguar riding allow-list";
  }
  if (!riding_jaguar && user.buffs().temporary_stats().GetValue(
                            CharacterTemporaryStat::kRideVehicle) != 0) {
    return "a Wild Hunter skill on another vehicle";
  }
  return std::nullopt;
}

// DoActiveSkill 0x15523A4 refuses with StringPool 7622 without a jaguar
LONEMS_SKILL_USE_GATE(SkillId::kWildHunterJaguarRider) {
  if (GetRidingItem(Info(user)) == 0) {
    return "no jaguar captured";
  }
  return std::nullopt;
}

// DoActiveSkill 0x1552412 sends CP 506 for an out jaguar after the mount
LONEMS_SKILL_HANDLER(SkillId::kWildHunterJaguarRider) {
  SetRideVehicle(user, GetRidingItem(Info(user)));
  if (GetJaguarPhase(user).summoned()) {
    std::ignore = user.skills().SetSkillValue(
        skill.skill_id(), kMountDeadlineValue,
        util::NowSteadyMillis() + kMountUnsummonWindow.count());
  }
}

LONEMS_SKILL_EVENT(SkillId::kWildHunterJaguarRider, SkillEvent::kFieldTick) {
  const SkillValues& values = user.skills().skill_values();
  if (!values.Has(skill.skill_id()) ||
      util::NowSteadyMillis() <
          values.Get(skill.skill_id(), kMountDeadlineValue)) {
    return;
  }
  user.skills().ClearSkillValues(skill.skill_id());
  if (const JaguarPhase phase = GetJaguarPhase(user);
      phase.summoned() && phase.riding) {
    util::LogWarn("[WildHunter] {} mounted with no CP 506, jaguar removed",
                  user.character_id());
    RemoveJaguar(user);
  }
}

// DoActiveSkill_MobCapture sends CP 229 with the mob after its own checks
LONEMS_SKILL_USE_GATE(SkillId::kCitizenCapture) {
  if (request.target_mobs.count != 1) {
    return "no mob named";
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kCitizenCapture) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t character_level = user.character_data().character_stat().level;
  const uint32_t mob_id = request.target_mobs.list().front();
  const mob::Mob* mob = field->mob_pool().Find(mob_id);
  CaptureResult result = CaptureResult::kNotCapturable;
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = user.position().x, .y = user.position().y},
      (user.position().move_action & 1) != 0);
  if (mob != nullptr && !mob->dead() && !mob->IsBossMob() && rect &&
      rect->Contains({.x = mob->x(), .y = mob->y()},
                     constants::kCaptureRectSlack) &&
      mob->mob_template().level() <= character_level &&
      !IsNotCapturableMob(mob->template_id()) &&
      !CheckOverlapMob(Info(user), mob->template_id())) {
    result = mob->hp() * util::kPercent > mob->max_hp() * data.x()
                 ? CaptureResult::kHpTooHigh
                 : CaptureResult::kCaptured;
  }
  if (result == CaptureResult::kCaptured) {
    const int32_t template_id = mob->template_id();
    if (IsJaguarMob(template_id)) {
      std::ignore = GiveJaguar(
          user, static_cast<uint8_t>(template_id - constants::kFirstJaguarMob +
                                     constants::kFirstJaguarRidingType));
    } else {
      WildHunterInfo& info = MutableInfo(user);
      const size_t slot =
          info.captured_mob_index % constants::kCapturedMobSlots;
      *CapturedMobs(info)[slot] = static_cast<uint32_t>(template_id);
      info.captured_mob_index =
          static_cast<uint8_t>((slot + 1) % constants::kCapturedMobSlots);
      user.MarkDirty();
      SendWildHunterInfo(user);
    }
    std::ignore = field->RemoveMob(mob_id, mob::MobLeaveType::kDie,
                                   field::FieldClock::now());
  }
  util::LogInfo("[WildHunter] {} capture of mob {} result {}",
                user.character_id(), mob_id, std::to_underlying(result));
  user.socket().SendPacket(net::packets::user::UserEffectLocalCaptureResult(
      skill.skill_id(), character_level, level, std::to_underlying(result)));
  if (user.field() != nullptr) {
    user.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteCaptureResult(
            user.character_id(), skill.skill_id(), character_level, level,
            std::to_underlying(result)),
        &user);
  }
}

// 0x1541370 picks a captured mob with GetRandomCapturedMob and a spot ahead
LONEMS_SKILL_USE_GATE(SkillId::kCitizenCallOfTheHunter) {
  if (!request.called_mob) {
    return "no captured mob named";
  }
  if (!CheckOverlapMob(Info(user), request.called_mob->template_id)) {
    return "a mob not captured";
  }
  if (std::abs(request.called_mob->x - user.position().x) >
          constants::kCallOfTheHunterReach ||
      std::abs(request.called_mob->y - user.position().y) >
          constants::kCallOfTheHunterReach) {
    return "a spot out of reach";
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kCitizenCallOfTheHunter) {
  if (!request.called_mob) {
    return;
  }
  const int32_t character_level = user.character_data().character_stat().level;
  const CalledMob& called = *request.called_mob;
  user.socket().SendPacket(net::packets::user::UserEffectLocalCallOfTheHunter(
      skill.skill_id(), character_level, level, called.left, called.x,
      called.y));
  if (user.field() != nullptr) {
    user.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteCallOfTheHunter(
            user.character_id(), skill.skill_id(), character_level, level,
            called.left, called.x, called.y),
        &user);
  }
}

}  // namespace lonems::game::skill
