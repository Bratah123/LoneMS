#include "game/field/dojang/dojang_skill.h"

#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/field/dojang/dojang.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"

namespace lonems::game::field {

namespace {

using skill::SkillId;
using stat::CharacterTemporaryStat;

// CWvsContext::OnSessionValue 0x16A6E80 key 5404 -> CWvsContext+29144
constexpr std::string_view kDojangEnergyKey = "energy";
// CWvsContext::OnFieldSetVariable 0x1687650 key 6497 -> CWvsContext+29364
constexpr std::string_view kDojangBambooKey = "Bamboo_Used";

std::optional<std::string_view> CheckDojangArt(const user::User& user,
                                               const int32_t id,
                                               const bool bamboo) {
  if (skill::GetSkillRoot(id) !=
      skill::GetNoviceSkillRoot(skill::JobOf(user))) {
    return "another job's Dojo art";
  }
  if (!CanUseDojangArt(user, bamboo)) {
    return "Dojo art unavailable on this floor or without full energy";
  }
  return std::nullopt;
}

combat::AttackGate CheckDojangAttack(user::User& user,
                                     const combat::AttackRequest& request,
                                     const wz::SkillLevelData&,
                                     std::chrono::steady_clock::time_point) {
  if (request.type != combat::AttackType::kMelee || request.area_dot ||
      !IsDojangBambooRain(request.skill_id)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "not a Bamboo Rain melee attack"};
  }
  if (const auto reason = CheckDojangArt(user, request.skill_id, true)) {
    return {.result = combat::AttackGateResult::kRefuse, .reason = *reason};
  }
  return {.result = combat::AttackGateResult::kAllow, .reason = {}};
}

std::optional<std::string_view> CheckDojangCast(const user::User& user,
                                                const wz::SkillEntry& skill,
                                                int32_t,
                                                const skill::SkillUseRequest&) {
  if (IsDojangBambooRain(skill.skill_id())) {
    return "Bamboo Rain requires a melee attack";
  }
  return CheckDojangArt(user, skill.skill_id(), false);
}

void CastDojangBuff(user::User& user, const wz::SkillEntry& entry,
                    const int32_t level, const skill::SkillUseRequest&) {
  if (!SpendDojangEnergy(user, false)) {
    return;
  }
  const bool invincible = skill::GetNoviceSkillFromRace(entry.skill_id()) ==
                          SkillIdValue(SkillId::kNoviceInvincibility);
  const stat::TemporaryStatEntry buff = skill::MakeSkillTemporaryStat(
      invincible ? CharacterTemporaryStat::kDojangInvincible
                 : CharacterTemporaryStat::kDojangBerserk,
      entry.GetLevelData(level).x(), entry, level,
      stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&buff, 1));
}

[[maybe_unused]] const bool kDojangArtsRegistered = [] {
  using job::Job;
  for (const Job root :
       {Job::kNovice, Job::kNoblesse, Job::kLegend, Job::kEvanJr,
        Job::kMercedesJr, Job::kPhantomJr, Job::kLuminousJr, Job::kHiddenJr,
        Job::kCitizen, Job::kDSlayerJr, Job::kResHybridJr, Job::kHayatoJr,
        Job::kKannaJr, Job::kMichael0, Job::kKaiserJr, Job::kABursterJr,
        Job::kZeroJr, Job::kBeastTamerJr}) {
    for (const SkillId art :
         {SkillId::kNoviceBambooRain, SkillId::kNoviceInvincibility,
          SkillId::kNovicePowerExplosion}) {
      const int32_t id =
          JobId(root) * skill::kSkillsPerRoot + SkillIdValue(art);
      combat::RegisterAttackGate(id, CheckDojangAttack);
      skill::RegisterSkillUseGate(id, CheckDojangCast);
      if (art != SkillId::kNoviceBambooRain) {
        skill::RegisterSkillHandler(id, CastDojangBuff);
      }
    }
  }
  return true;
}();

}  // namespace

bool IsDojangBambooRain(const int32_t skill_id) {
  return skill::GetNoviceSkillFromRace(skill_id) ==
         SkillIdValue(SkillId::kNoviceBambooRain);
}

void SendDojangEnergy(const user::User& user, const int32_t energy) {
  std::array<char, std::numeric_limits<int32_t>::digits10 + 2> digits;
  const char* const end =
      std::to_chars(digits.data(), digits.data() + digits.size(), energy).ptr;
  user.socket().SendPacket(net::packets::wvs_context::SessionValue(
      kDojangEnergyKey, std::string_view(digits.data(), end)));
}

net::OutPacket DojangBambooUsed(const bool used) {
  return net::packets::wvs_context::FieldSetVariable(kDojangBambooKey,
                                                     used ? "1" : "0");
}

void ResetDojangSkills(user::User& user) {
  for (const auto stat : {CharacterTemporaryStat::kDojangInvincible,
                          CharacterTemporaryStat::kDojangBerserk}) {
    const int32_t reason = user.buffs().temporary_stats().GetReason(stat);
    if (reason <= 0) {
      continue;
    }
    const int32_t art = skill::GetNoviceSkillFromRace(reason);
    if (art == SkillIdValue(SkillId::kNoviceInvincibility) ||
        art == SkillIdValue(SkillId::kNovicePowerExplosion)) {
      user.buffs().ResetTemporaryStat(reason);
    }
  }
}

}  // namespace lonems::game::field
