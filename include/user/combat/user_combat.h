#ifndef LONEMS_USER_COMBAT_USER_COMBAT_H_
#define LONEMS_USER_COMBAT_USER_COMBAT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/combat.h"
#include "game/combat/grenade.h"
#include "game/constants/skill/bonus_attack_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/object_slots.h"
#include "game/mob/mob_stat_flag.h"
#include "game/revive/revive.h"
#include "game/skill/area_dot_request.h"
#include "game/skill/skill_event.h"
#include "user/mob_skill_victim_state.h"
#include "user/user.h"

namespace lonems::game::combat {
class CalcDamageSkillSource;
class DamageReplay;
class MobHitReplay;
class SummonedDamageReplay;
struct AttackCount;
struct AttackDraws;
struct AttackReplayInput;
struct FreshMobStatus;
struct HitReplay;
struct MobHitInput;
struct MobHitLoss;
struct ReplaySession;
struct SummonedReplayInput;
struct TemporaryReplayState;
}  // namespace lonems::game::combat

namespace lonems::game::field {
class Field;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::game::mob {
class Mob;
}  // namespace lonems::game::mob

namespace lonems::game::skill {
struct FinalAttackRequest;
}  // namespace lonems::game::skill

namespace lonems::game::stat {
class TemporaryStats;
struct PassiveSkillData;
struct TemporaryStatChanges;
}  // namespace lonems::game::stat

namespace lonems::game::summoned {
class Summoned;
struct SummonedAttackRequest;
}  // namespace lonems::game::summoned

namespace lonems::wz {
class SkillEntry;
class SkillLevelData;
}  // namespace lonems::wz

namespace lonems::user {

enum class DeathHpSend : uint8_t;

// Where an attack gate says the skill's hit test is centred
struct AttackOrigin {
  int32_t skill_id = 0;
  game::combat::AttackPoint point;
  int32_t extra_reach_x = 0;
};

// ReviveInPlace's percent for a revive to full HP
inline constexpr int32_t kReviveFullHpPercent = 100;

enum class DeathCountUiKind : uint8_t {
  kNone,
  kRemainLife,
  kDeathCountInfo,
};

struct DeathCountUi {
  DeathCountUiKind kind = DeathCountUiKind::kNone;
  int32_t value = 0;
};

// CalcDamage::SetSeed takes three seeds from SetField
inline constexpr size_t kDamageSeedCount = 3;
using DamageSeeds = std::array<uint32_t, kDamageSeedCount>;

class UserCombat {
 public:
  explicit UserCombat(User& user);
  UserCombat(const UserCombat&) = delete;
  UserCombat& operator=(const UserCombat&) = delete;
  UserCombat(UserCombat&&) = delete;
  UserCombat& operator=(UserCombat&&) = delete;
  ~UserCombat();
  // A paid shot whose ReserveToMakePhysicalShape body has not come yet
  struct ShotBodyPermit {
    int32_t skill_id = 0;
    std::chrono::steady_clock::time_point expire;
  };
  // An LP 642 whose CP 392 has not come yet
  struct PendingDodgeReady {
    int32_t skill_id = 0;
    // The CP 111 update time of the evaded hit, the client clock at the send
    uint32_t update_time = 0;
    std::chrono::steady_clock::time_point sent;
  };
  // The mob a GuidedBullet marked before its last set or reset, 0 for none
  struct GuidedBulletStep {
    int32_t previous_mob_id = 0;
    std::chrono::steady_clock::time_point changed_at;
    bool moved = false;
  };
  // The CP 146s whose attack has not come yet, empty in every new field
  [[nodiscard]] game::skill::HeldAreaDotRequests& held_area_dots() {
    return held_area_dots_;
  }
  // A value CheckDragonFury 0x16D5BB0 acks with CP 255. False when full
  bool SetClientCalcDamageValue(int32_t skill_id, size_t index, int64_t value);
  // The skill's whole set at once, which one CP 255 acknowledges
  bool SetClientCalcDamageValues(int32_t skill_id,
                                 std::span<const int64_t> values);
  [[nodiscard]] const game::skill::ClientCalcDamageValues&
  client_calc_damage_values() const {
    return client_calc_damage_values_;
  }
  [[nodiscard]] game::skill::ClientCalcDamageValues&
  mutable_client_calc_damage_values() {
    return client_calc_damage_values_;
  }
  [[nodiscard]] const std::optional<game::combat::RepeatSkill>& repeat_skill()
      const {
    return repeat_skill_;
  }
  // A new cast replaces the pending one, as the client's single slot does
  void SetSerialAttack(const game::combat::SerialAttack& serial) {
    serial_attack_ = serial;
  }
  [[nodiscard]] std::optional<game::combat::SerialAttack> TakeSerialAttack() {
    return std::exchange(serial_attack_, std::nullopt);
  }
  [[nodiscard]] const DamageSeeds& damage_seeds() const {
    return damage_seeds_;
  }
  // CalcDamage +0, seeded with damage_seeds() as the client seeds it
  [[nodiscard]] const game::combat::DamageReplay& damage_replay() const;
  [[nodiscard]] game::combat::DamageReplay& mutable_damage_replay();
  // CalcDamage +0x40 and +0x104, which CP 111 draws
  [[nodiscard]] const game::combat::MobHitReplay& mob_hit_replay() const;
  [[nodiscard]] game::combat::MobHitReplay& mutable_mob_hit_replay();
  // CalcDamage +0xA0, which CP 503 summon attacks draw
  [[nodiscard]] const game::combat::SummonedDamageReplay&
  summoned_damage_replay() const;
  [[nodiscard]] game::combat::SummonedDamageReplay&
  mutable_summoned_damage_replay();
  // Every P/MDamageForSvM input of one CP 503. skills must outlive it
  [[nodiscard]] game::combat::SummonedReplayInput MakeSummonedReplayInput(
      const game::summoned::Summoned& summoned,
      const game::summoned::SummonedAttackRequest& request,
      const game::combat::CalcDamageSkillSource& skills) const;
  // Every P/MDamageForPvM input of one attack. skills must outlive it
  [[nodiscard]] game::combat::AttackReplayInput MakeAttackReplayInput(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      const game::combat::CalcDamageSkillSource& skills,
      const game::combat::AttackCount& count) const;
  void RecordFreshMobStatus(const game::mob::Mob& mob,
                            game::mob::MobStatFlag stat,
                            std::chrono::steady_clock::time_point now);
  void ClearFreshMobStatuses() { fresh_mob_status_count_ = 0; }
  [[nodiscard]] std::span<const game::combat::FreshMobStatus>
  fresh_mob_statuses() const;
  // The lines and targets the client's sender gives this attack
  [[nodiscard]] game::combat::AttackCount GetAttackCount(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      int32_t skill_level,
      const game::combat::CalcDamageSkillSource& skills) const;
  // The same under other temporary stats, such as ones that just ended
  [[nodiscard]] game::combat::AttackCount GetAttackCount(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      int32_t skill_level, const game::combat::CalcDamageSkillSource& skills,
      const game::stat::TemporaryStats& temporary) const;
  // CUserLocal::GetTotalCHUC 0x149E280
  [[nodiscard]] int32_t GetTotalChuc() const;
  // CUserLocal::GetStarForceClass 0x1488DA0, 5 outside a field
  [[nodiscard]] int32_t GetStarForceClass() const;
  // Every P/MDamageForMvP input of one CP 111. skills must outlive it
  [[nodiscard]] game::combat::MobHitInput MakeMobHitInput(
      const game::combat::HitRequest& hit,
      const game::combat::CalcDamageSkillSource& skills) const;
  // CP 111 lined up with the client's +0x40 and +0x104 streams
  [[nodiscard]] game::combat::HitReplay ReplayMobHit(
      const game::combat::HitRequest& hit,
      std::chrono::steady_clock::time_point now);
  // A CP 504 mob hit on a summon, on the owner's +0x104 stream
  [[nodiscard]] game::combat::HitReplay ReplaySummonedHit(
      const game::combat::HitRequest& hit,
      std::chrono::steady_clock::time_point now);
  // One LP 614 line a second about a mismatch, more counts the rest
  void NotifyDamageMismatch(std::string_view what, int32_t client,
                            int32_t server, uint32_t more,
                            std::chrono::steady_clock::time_point now);
  // One LP 614 line a second per kind, the reason is in the log line
  void NotifyCombatNotice(game::combat::CombatNotice kind,
                          std::string_view what,
                          std::chrono::steady_clock::time_point now);
  void TakeAttackPosition(int16_t x, int16_t y);

  // CP 105 / 106 / 107 once drawn: skill, count, MP, keydown checks, field
  void OnAttack(const game::combat::AttackRequest& request,
                const game::combat::AttackDraws& draws,
                std::chrono::steady_clock::time_point now);
  // CP 111 after Field::OnUserHitByMob bounded it: HP, 0 is death
  void OnHit(int32_t damage, int32_t power_transfer = 0,
             bool viper_revenge = false, int32_t damage_before_guard = 0,
             uint32_t mob_id = 0);
  // A mob's CP 111 hit after its guards: the MP, the Meso Guard mesos, the HP
  void OnMobHit(const game::combat::MobHitLoss& loss, uint32_t mob_id);
  // A mob counter's HP after BlessOfDarkness (0 for an admin). What it took
  int32_t OnCounterHit(int32_t counter);
  void OnDied();
  void ReturnIfRevivedWithoutLives();
  [[nodiscard]] const DeathCountUi& death_count_ui() const {
    return death_count_ui_;
  }
  void set_death_count_ui(const DeathCountUi& ui) { death_count_ui_ = ui; }
  // The death return (CP 85 target 0): HP back, the client's buff clear
  void Revive();
  // CP 85 type 1 under the Respawn Token offer: spends one, the Pass none
  [[nodiscard]] bool UseUpgradeTomb();
  // CP 300 from CWvsContext::UI_CloseBuffProtector 0x16A2A30
  void OnProtectBuffOnDieItemRequest();
  // CP 124 from CUserLocal::RequestUpgradeTombEffect 0x1499430
  void OnUpgradeTombEffectRequest(int32_t item_id, int32_t x, int32_t y);
  // A revive skill: hp_percent of max HP where the user lies, at least 1
  void ReviveInPlace(int32_t skill_id, int32_t level, int32_t hp_percent);
  // An LP 529-575 relay, scaled down past the crowd pivot unless essential
  [[nodiscard]] bool TakeRemoteRelay(std::chrono::steady_clock::time_point now,
                                     bool essential);
  [[nodiscard]] bool TakeRemoteRelay(std::chrono::steady_clock::time_point now,
                                     bool essential, size_t field_users);
  [[nodiscard]] const std::optional<PendingOnekill>& pending_onekill() const {
    return pending_onekill_;
  }
  void ArmOnekill(const PendingOnekill& pending) { pending_onekill_ = pending; }
  void ClearOnekill() { pending_onekill_.reset(); }
  [[nodiscard]] bool invulnerable() const { return invulnerable_; }
  void set_invulnerable(const bool invulnerable) {
    invulnerable_ = invulnerable;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point mob_ban_ready_at() const {
    return mob_ban_ready_at_;
  }
  void set_mob_ban_ready_at(const std::chrono::steady_clock::time_point at) {
    mob_ban_ready_at_ = at;
  }
  // LP 536 to the field for a rider shot on the Wild Hunter jaguar
  void OnMovingShootAttackPrepare(
      const game::combat::MovingShootAttackPrepareRequest& request,
      std::chrono::steady_clock::time_point now);
  // Sends LP 723 and the ticket its CP 105 / 107 needs. False when refused
  bool RequestBonusAttack(int32_t skill_id, std::span<const uint32_t> mob_ids,
                          int32_t attack_count,
                          std::chrono::steady_clock::time_point now,
                          std::chrono::milliseconds mob_delay =
                              game::constants::kBonusAttackMobDelay);
  void ClearBonusAttack() { bonus_attack_count_ = 0; }
  // An open LP 723 of the skill names the mob, its CP 105 / 107 yet to come
  [[nodiscard]] bool HasBonusAttackOn(
      int32_t skill_id, uint32_t mob_id,
      std::chrono::steady_clock::time_point now) const;
  // CP 145 after an accepted skill attack: LP 672 when the final attack procs
  void OnFinalAttackRequest(const game::skill::FinalAttackRequest& request,
                            std::chrono::steady_clock::time_point now);
  // A gate's attack hits around the point, its x reach widened by extra
  void SetAttackOrigin(int32_t skill_id, game::combat::AttackPoint point,
                       int32_t extra_reach_x);
  [[nodiscard]] const std::optional<AttackOrigin>& attack_origin() const {
    return attack_origin_;
  }
  // The live source grenade of a chain attack whose chain is due, kept
  [[nodiscard]] std::optional<game::combat::Grenade> TakeGrenadeChain(
      int32_t chain_skill_id, std::optional<int32_t> near_x,
      std::chrono::steady_clock::time_point now);
  // LP 330 set to the others: the trail the remote view and field 68 draw
  void SetFlashfireTrail(int32_t level, int16_t x, int16_t y);
  // LP 330 teleport or clear to the others, and the remote view ends
  void ClearFlashfireTrail(bool teleported);
  // Sends LP 622. The next shot CheckApplyExJablin passes carries jablin
  void GrantExJablin();
  [[nodiscard]] bool ex_jablin_granted() const { return ex_jablin_granted_; }
  // LP 642 for a hit the dodge skill evaded, at most once per its time
  void SendDodgeSkillReady(int32_t skill_id, uint32_t update_time,
                           std::chrono::steady_clock::time_point now);
  // The end time the client stored for the last LP 642
  void OnMicroBuffEndTime(int32_t skill_id, uint32_t end_time,
                          std::chrono::steady_clock::time_point now);
  // LP 575 to the others for a learned grenade skill's throw
  void OnThrowGrenade(const game::combat::ThrowGrenadeRequest& request,
                      std::chrono::steady_clock::time_point now);
  // CP 256 of a shot body: no cast packet paid it, so the body pays the skill
  void OnShotBodyRequest(const game::field::B2BodyRequest& request,
                         std::chrono::steady_clock::time_point now);
  // LP 563 to the others
  void OnDestroyGrenade(const game::combat::DestroyGrenadeRequest& request);
  // A grenade of this user's in the air, or null
  [[nodiscard]] const game::combat::Grenade* FindGrenade(uint32_t key) const {
    return grenades_.Find(key);
  }
  bool SetMoveGrenade(uint32_t key, int32_t speed_x,
                      std::chrono::steady_clock::time_point now) {
    return grenades_.SetMove(key, speed_x, now);
  }
  void ClearGrenades();
  void Die(DeathHpSend hp_send);
  void NoteGuidedBulletStep(const game::stat::TemporaryStatChanges& changes);
  // User::User seeds every damage replay from the same seeds
  void SeedDamageReplays();
  // The plain resets of User::OnEnterField, for the new CUserLocal
  void OnEnterField();
  // The plain resets of User::OnLeaveField
  void OnLeaveField();

  [[nodiscard]] game::combat::GrenadeSlots& mutable_grenades() {
    return grenades_;
  }
  [[nodiscard]] GuidedBulletStep& mutable_guided_bullet_step() {
    return guided_bullet_step_;
  }
  [[nodiscard]] std::optional<game::combat::RepeatSkill>&
  mutable_repeat_skill() {
    return repeat_skill_;
  }

 private:
  User& user_;
  // A Safety Charm in place of the death's EXP loss. False when none is held
  bool SpendSafetyCharm(int64_t now);
  // The live grenade an attack carries the key of, its pass taken
  [[nodiscard]] bool TakeGrenadePass(const game::combat::AttackRequest& request,
                                     const wz::SkillLevelData& data,
                                     std::chrono::steady_clock::time_point now);
  // Spends the LP 723 ticket the attack fits, or says why none does
  [[nodiscard]] std::expected<game::combat::BonusAttackTicket, std::string_view>
  TakeBonusAttack(const game::combat::AttackRequest& request,
                  std::chrono::steady_clock::time_point now);
  // A CP 109's own live area of its skill, each target inside and paced
  [[nodiscard]] std::optional<std::string_view> CheckAreaDotAttack(
      const game::combat::AttackRequest& request,
      const wz::SkillLevelData& data,
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool IsUpgradeTombAllowedHere() const;
  // The CWvsContext values the client may still have computed with
  void AddCalcDamageValuesVariants(
      game::combat::AttackReplayInput& input) const;
  // The mark on the mob it left less than kGuidedBulletStepWindow ago
  void AddGuidedBulletVariant(game::combat::AttackReplayInput& input) const;
  // One variant per LP 45 / 46 below that depth, reverted from those stats
  void AddTemporaryVariants(game::combat::AttackReplayInput& input,
                            const game::combat::ReplaySession& session,
                            const game::combat::CalcDamageSkillSource& skills,
                            const wz::SkillEntry* skill,
                            const game::stat::PassiveSkillData& psd,
                            const game::stat::TemporaryStats& from,
                            size_t below) const;
  // Rebuilds a kLineCount input from the pending depth that gives its lines
  [[nodiscard]] std::optional<size_t> TakeEarlierAttackCount(
      game::combat::AttackReplayInput& input,
      const game::combat::ReplaySession& session,
      const game::combat::CalcDamageSkillSource& skills,
      const wz::SkillEntry* skill,
      const game::stat::PassiveSkillData& psd) const;
  [[nodiscard]] bool FitsPendingAttackCount(
      const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
      int32_t skill_level, const game::combat::CalcDamageSkillSource& skills,
      std::chrono::steady_clock::time_point now) const;
  // -1 unless a GuidedBullet mark moved inside kGuidedBulletStepWindow
  [[nodiscard]] int32_t GetGuidedBulletBefore() const;
  // 0 for the user's own. Nullopt when the user owns no clone of that skill
  [[nodiscard]] std::optional<game::field::ObjectId> FindCloneSummoned(
      uint32_t by_summoned_id) const;
  void ApplyCalcDamageValuesOutcome(
      const game::combat::AttackReplayInput& input,
      const game::combat::AttackResult& result);
  // CUser::SetUserCloneSummonedBehavior 0x1416A00
  void FinishCloneAttack(const game::combat::AttackRequest& request,
                         game::field::ObjectId clone_id);
  // Nullopt when it is no free repeat (TryDoingRepeatSkill 0x15565A0)
  [[nodiscard]] std::optional<game::combat::RepeatSkill> FindRepeatAttack(
      int32_t skill_id, const wz::SkillLevelData& skill,
      std::chrono::steady_clock::time_point now) const;
  // The last skill attack the field accepted, which one CP 145 may extend
  struct AcceptedAttack {
    int32_t skill_id = 0;
    bool hit = false;
    std::chrono::steady_clock::time_point at;
  };
  // An LP 672 final attack, which the next attack with its skill uses up
  struct FinalAttackPermit {
    int32_t skill_id = 0;
    std::chrono::steady_clock::time_point expire;
  };
  std::optional<PendingOnekill> pending_onekill_;
  bool invulnerable_ = false;
  std::chrono::steady_clock::time_point mob_ban_ready_at_;
  game::revive::DeathProtection death_protection_;
  game::combat::GrenadeSlots grenades_;
  std::optional<game::combat::RepeatSkill> repeat_skill_;
  std::optional<game::combat::SerialAttack> serial_attack_;
  std::array<game::combat::BonusAttackTicket,
             game::constants::kMaxBonusAttackTickets>
      bonus_attacks_{};
  size_t bonus_attack_count_ = 0;
  // The skill of the last accepted CP 110, until the next attack logs it
  std::optional<int32_t> moving_shoot_prepare_skill_;
  std::optional<AcceptedAttack> last_skill_attack_;
  std::optional<FinalAttackPermit> final_attack_permit_;
  std::optional<ShotBodyPermit> shot_body_permit_;
  // CUserLocal +0xBC38: the source skill of the last LP 672, 0 since SetField
  int32_t final_attack_source_skill_ = 0;
  std::optional<AttackOrigin> attack_origin_;
  // CUserLocal +0xD40C, which LP 622 sets and a jablin shot clears
  bool ex_jablin_granted_ = false;
  // CUserLocal::CMicroBuff +0xD5B4, empty in every new field like the client's
  std::array<game::combat::MicroBuffEndTime, game::constants::kMaxMicroBuffs>
      micro_buffs_{};
  size_t micro_buff_count_ = 0;
  std::optional<PendingDodgeReady> pending_dodge_ready_;
  // The last LP 642, so a dodge skill sends at most one per its time
  std::chrono::steady_clock::time_point last_dodge_ready_;
  // The remote flood guard budget, in thousandths of a packet
  int64_t remote_relay_budget_ = 0;
  std::chrono::steady_clock::time_point remote_relay_refilled_;
  game::skill::HeldAreaDotRequests held_area_dots_;
  size_t fresh_mob_status_count_ = 0;
  game::skill::ClientCalcDamageValues client_calc_damage_values_;
  GuidedBulletStep guided_bullet_step_;
  // The scratch slot TakeEarlierAttackCount keeps the base attacker's stats in
  static constexpr size_t kAttackCountReplayState =
      game::constants::kMaxTemporaryReplayVariants;
  // Scratch for the replay's earlier states, made by the first attack using it
  using TemporaryReplayStates =
      std::array<game::combat::TemporaryReplayState,
                 game::constants::kMaxTemporaryReplayVariants + 1>;
  mutable std::unique_ptr<TemporaryReplayStates> temporary_replay_states_;
  DamageSeeds damage_seeds_{};
  // The replays and fresh mob statuses, whose types this header only names
  struct ReplayState;
  std::unique_ptr<ReplayState> replay_state_;
  game::combat::ReplayLogLimit damage_notice_;
  std::array<game::combat::ReplayLogLimit, game::combat::kCombatNoticeKinds>
      combat_notices_{};
  DeathCountUi death_count_ui_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMBAT_USER_COMBAT_H_
