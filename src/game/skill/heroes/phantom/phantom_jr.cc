#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/combat/combat.h"
#include "game/constants/job/phantom_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/heroes/phantom/phantom.h"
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
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using constants::JudgementCard;
using stat::CharacterTemporaryStat;

// The kPhantomDeckSkill SkillValues slot, CUserLocal+54100
constexpr size_t kDeckSlot = 0;
constexpr int32_t kDeckSkill = SkillIdValue(kPhantomDeckSkill);
constexpr int32_t kUpgradedDeckSkill =
    SkillIdValue(SkillId::kPhantomJrJudgmentDraw1210);
// The most cards one Judgment Draw fires, 20031210's u
constexpr size_t kMaxJudgmentDrawCards = 10;

[[nodiscard]] std::optional<std::string_view> CheckFullDeck(
    const user::User& user, const int32_t needed) {
  if (GetDeck(user) < needed) {
    return std::string_view("the deck is not full");
  }
  return std::nullopt;
}

// Its text: Carte Noir attacks u times, each card at a mob in reach
void FireJudgmentDrawCards(user::User& user, const int32_t count) {
  field::Field* field = user.field();
  const int32_t carte = GetCarteSkill(user);
  if (field == nullptr || field->rng() == nullptr || carte == 0 || count <= 0) {
    return;
  }
  std::array<uint32_t, kMaxJudgmentDrawCards> mobs{};
  size_t found = 0;
  const user::FieldPosition& caster = user.position();
  for (const mob::Mob& mob : field->mob_pool().mobs()) {
    if (found == mobs.size()) {
      break;
    }
    if (!mob.dead() &&
        std::abs(mob.x() - caster.x) <= constants::kJudgmentDrawCardRange &&
        std::abs(mob.y() - caster.y) <= constants::kJudgmentDrawCardRange) {
      mobs[found++] = mob.object_id();
    }
  }
  if (found == 0) {
    return;
  }
  util::Rng& rng = *field->rng();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const size_t cards =
      std::min(static_cast<size_t>(count), kMaxJudgmentDrawCards);
  for (size_t card = 0; card < cards; ++card) {
    const auto pick =
        static_cast<size_t>(rng.NextInt(0, static_cast<int32_t>(found) - 1));
    IssueCarte(
        user, carte, mobs[pick],
        constants::kJudgmentDrawCardDelayStep * static_cast<int32_t>(card),
        now);
  }
}

[[nodiscard]] int32_t GetJudgementValue(const JudgementCard card,
                                        const wz::SkillLevelData& data) {
  switch (card) {
    case JudgementCard::kDestin:
      return data.v();
    case JudgementCard::kMalheur:
      return data.w();
    case JudgementCard::kEndurance:
      return data.x() * constants::kJudgementResistanceScale;
    case JudgementCard::kDrain:
      return data.z();
  }
  return 0;
}

// CUser::OnEffect 0x14659E0 case 28 plays the path over any user, remote too
void ShowDrawnCard(user::User& user, const int32_t skill_id,
                   const JudgementCard card) {
  std::array<char, constants::kDrawnCardPathCapacity> buffer{};
  const auto written = std::format_to_n(buffer.data(), buffer.size(),
                                        constants::kDrawnCardPathFormat,
                                        skill_id / constants::kSkillRootDivisor,
                                        skill_id, std::to_underlying(card) - 1);
  const std::string_view path(
      buffer.data(),
      std::min(static_cast<size_t>(written.size), buffer.size()));
  user.socket().SendPacket(
      net::packets::user::UserEffectLocalAvatarOriented(path));
  if (const field::Field* field = user.field()) {
    field->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteAvatarOriented(user.character_id(),
                                                           path),
        &user);
  }
}

// DoActiveSkill 0x154B2B0 sends it only at a full deck, then clears its own
void DrawJudgement(user::User& user, const wz::SkillEntry& skill,
                   const int32_t level, const int32_t card_count) {
  ClearJudgementStack(user);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  FireJudgmentDrawCards(user, data.u());
  const field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const auto card =
      static_cast<JudgementCard>(field->rng()->NextInt(1, card_count));
  stat::TemporaryStatEntry judgement = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kJudgement, std::to_underlying(card), skill,
      level, stat::TemporaryStatClock::now());
  judgement.extra[constants::kJudgementValueExtra] =
      GetJudgementValue(card, data);
  user.SetTemporaryStat(std::span(&judgement, 1));
  ShowDrawnCard(user, skill.skill_id(), card);
  util::LogDebug("[Skill] {} Judgment Draw {} drew card {}",
                 user.character_id(), skill.skill_id(),
                 std::to_underlying(card));
}

}  // namespace

bool CanUpGradeJudgementUse(const user::User& user) {
  return user.character_data().character_stat().job ==
             job::JobId(job::Job::kPhantom4) &&
         user.GetLearnedSkill(kUpgradedDeckSkill).learned();
}

int32_t GetDeck(const user::User& user) {
  return static_cast<int32_t>(user.skill_values().Get(kDeckSkill, kDeckSlot));
}

int32_t GetMaxDeck(const user::User& user) {
  if (CanUpGradeJudgementUse(user)) {
    return constants::kMaxUpgradedDeckCount;
  }
  return user.GetLearnedSkill(kDeckSkill).learned() ? constants::kMaxDeckCount
                                                    : 0;
}

void AddDeck(user::User& user, const int32_t count) {
  const int32_t deck = GetDeck(user);
  const int32_t next = std::min(deck + std::max(count, 0), GetMaxDeck(user));
  if (next <= deck) {
    return;
  }
  std::ignore = user.SetSkillValue(kDeckSkill, kDeckSlot, next);
  SendDeck(user);
}

void ClearJudgementStack(user::User& user) {
  user.ClearSkillValues(kDeckSkill);
}

void SendDeck(user::User& user) {
  user.socket().SendPacket(
      net::packets::user::IncJudgementStackResponse(static_cast<uint8_t>(
          std::clamp(GetDeck(user), 0, constants::kMaxUpgradedDeckCount))));
}

int32_t GetCarteSkill(const user::User& user) {
  for (const SkillId carte :
       {SkillId::kPhantom4CarteNoir, SkillId::kPhantom2CarteBlanche}) {
    if (user.GetLearnedSkill(SkillIdValue(carte)).learned()) {
      return SkillIdValue(carte);
    }
  }
  return 0;
}

void IssueCarte(user::User& user, const int32_t carte_skill,
                const uint32_t mob_id, const int32_t start_delay,
                const std::chrono::steady_clock::time_point now) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const bool noir = carte_skill == SkillIdValue(SkillId::kPhantom4CarteNoir);
  const combat::ForceAtomInfo atom{
      .key = 0,
      .inc = noir ? constants::kCarteNoirInc : constants::kCarteBlancheInc,
      .first_impact = constants::kCarteFirstImpact,
      .second_impact = noir ? constants::kCarteNoirSecondImpact
                            : constants::kCarteBlancheSecondImpact,
      .angle = field->rng()->NextInt(constants::kCarteAngleMin,
                                     constants::kCarteAngleMax),
      .start_delay = start_delay,
      .start_x = constants::kCarteStartX,
      .start_y = constants::kCarteStartY,
      .create_time = 0,
      .max_hit_count = constants::kCarteMaxHitCount};
  user.IssueForceAtom(carte_skill, combat::ForceAtomType::kCarte, mob_id, atom,
                      now);
}

void DrainByJudgement(user::User& user, const combat::AttackResult& result) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  int64_t percent = 0;
  if (temporary.GetValue(CharacterTemporaryStat::kJudgement) ==
      std::to_underlying(JudgementCard::kDrain)) {
    percent += temporary.GetExtra(CharacterTemporaryStat::kJudgement,
                                  constants::kJudgementValueExtra);
  }
  if (temporary.GetValue(CharacterTemporaryStat::kFinalJudgement) ==
      constants::kFinalJudgementActive) {
    percent += temporary.GetExtra(CharacterTemporaryStat::kFinalJudgement,
                                  constants::kFinalJudgementDrainExtra);
  }
  if (percent <= 0 || user.dead()) {
    return;
  }
  int64_t damage = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    damage += std::max<int64_t>(target.damage, 0);
  }
  const int64_t cap = int64_t{user.basic_stat().mhp} *
                      constants::kJudgementDrainCapPercent / util::kPercent;
  const int64_t heal = std::min(damage * percent / util::kPercent, cap);
  if (heal > 0) {
    user.IncHp(static_cast<int32_t>(heal));
  }
}

LONEMS_SKILL_USE_GATE(SkillId::kPhantomJrJudgmentDraw1209) {
  return CheckFullDeck(user, constants::kMaxDeckCount);
}

LONEMS_SKILL_HANDLER(SkillId::kPhantomJrJudgmentDraw1209) {
  DrawJudgement(user, skill, level, constants::kJudgmentDrawCardCount);
}

LONEMS_SKILL_USE_GATE(SkillId::kPhantomJrJudgmentDraw1210) {
  if (!CanUpGradeJudgementUse(user)) {
    return std::string_view("CanUpGradeJudgementUse does not hold");
  }
  return CheckFullDeck(user, constants::kMaxUpgradedDeckCount);
}

LONEMS_SKILL_HANDLER(SkillId::kPhantomJrJudgmentDraw1210) {
  DrawJudgement(user, skill, level, constants::kUpgradedJudgmentDrawCardCount);
}

// The Drain card's hook, which also takes FinalJudgement's share
LONEMS_SKILL_EVENT(SkillId::kPhantomJrJudgmentDraw1210,
                   SkillEvent::kAttackResolved) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (event.attack_resolved.result == nullptr ||
      temporary.GetValue(CharacterTemporaryStat::kJudgement) !=
          std::to_underlying(JudgementCard::kDrain) ||
      temporary.GetReason(CharacterTemporaryStat::kJudgement) !=
          skill.skill_id()) {
    return;
  }
  DrainByJudgement(user, *event.attack_resolved.result);
}

// A new field's CUserLocal starts at 0, so the client shows the server's deck
LONEMS_SKILL_EVENT(kPhantomDeckSkill, SkillEvent::kEnterField) {
  if (GetMaxDeck(user) > 0) {
    SendDeck(user);
  }
}

// DoActiveSkill_PhantomShroud 0x1541A30 cancels instead of recasting
LONEMS_SKILL_USE_GATE(SkillId::kPhantomJrShroudWalk) {
  if (user.temporary_stats().GetReason(CharacterTemporaryStat::kInvisible) ==
      skill.skill_id()) {
    return std::string_view("Shroud Walk is already held");
  }
  return std::nullopt;
}

// CUser::IsShroud 0x1489210 reads n. Its second press is a CP 230
LONEMS_SKILL_HANDLER(SkillId::kPhantomJrShroudWalk) {
  const stat::TemporaryStatEntry shroud = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kInvisible, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&shroud, 1));
}

// CheckLocalUserInDetectedScope 0xBAEBE0 tests Sneak. A guard sends CP 230
LONEMS_SKILL_HANDLER(SkillId::kPhantomJrGhostwalk) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSneak, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSpeed, data.speed(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// DoActiveSkill_PatrolAttract 0x1537430 tosses the coin with no CP 229
LONEMS_SKILL_HANDLER(SkillId::kPhantomJrChumpChange) {}

}  // namespace lonems::game::skill
