#ifndef LONEMS_GAME_SKILL_HEROES_PHANTOM_PHANTOM_H_
#define LONEMS_GAME_SKILL_HEROES_PHANTOM_PHANTOM_H_

#include <chrono>
#include <cstdint>

#include "game/combat/combat.h"
#include "game/skill/heroes/phantom/steal.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The skill whose SkillValues slot 0 holds the deck, CUserLocal+54100
inline constexpr SkillId kPhantomDeckSkill =
    SkillId::kPhantomJrJudgmentDraw1209;

// CanUpGradeJudgementUse 0x149AF30: job 2412 with 20031210 learned
[[nodiscard]] bool CanUpGradeJudgementUse(const user::User& user);
// The deck as the server last told the client with LP 646
[[nodiscard]] int32_t GetDeck(const user::User& user);
// 40 when upgraded, 20 with 20031209, else 0
[[nodiscard]] int32_t GetMaxDeck(const user::User& user);
// Adds up to the cap and sends LP 646 when the deck changed
void AddDeck(user::User& user, int32_t count);
// CUserLocal::ClearJudgementStack 0x14C4AD0, which the client runs itself
void ClearJudgementStack(user::User& user);
// LP 646 with the server's deck
void SendDeck(user::User& user);
// Carte Noir when learned, else Carte Blanche, 0 with neither
[[nodiscard]] int32_t GetCarteSkill(const user::User& user);
// LP 411 type 1: one card of carte_skill at the mob, with its permit
void IssueCarte(user::User& user, int32_t carte_skill, uint32_t mob_id,
                int32_t start_delay, std::chrono::steady_clock::time_point now);
// A card at each critical target on a prop roll, one deck each
void ProcCartes(user::User& user, const wz::SkillEntry& carte, int32_t level,
                const SkillEventData::AttackResolved& attack);
// Judgement Drain and FinalJudgement heal z% of the damage, capped
void DrainByJudgement(user::User& user, const combat::AttackResult& result);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_PHANTOM_PHANTOM_H_
