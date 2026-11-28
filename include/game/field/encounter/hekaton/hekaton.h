#ifndef LONEMS_GAME_FIELD_ENCOUNTER_HEKATON_HEKATON_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_HEKATON_HEKATON_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>

#include "game/constants/boss/hekaton_constants.h"
#include "game/field/encounter/encounter.h"
#include "wz/field_skill_info.h"

namespace lonems::wz {
class GameData;
struct Portal;
}  // namespace lonems::wz

namespace lonems::game::field {

struct HekatonPartAlive {};
struct HekatonPartSealed {
  FieldClock::time_point revive_at;
};
using HekatonPartPhase = std::variant<HekatonPartAlive, HekatonPartSealed>;

struct HekatonCoreShielded {};
struct HekatonCoreOpen {
  FieldClock::time_point closes_at;
};
struct HekatonCoreDead {};
using HekatonCorePhase =
    std::variant<HekatonCoreShielded, HekatonCoreOpen, HekatonCoreDead>;

enum class HekatonCastStep : uint8_t {
  // LP 958 sent, the carrier packet follows kFieldSkillReadyLead later
  kReady,
  // 1011 only: the lifted targets land interval later
  kLift,
};

struct HekatonCast {
  size_t row = 0;
  HekatonCastStep step = HekatonCastStep::kReady;
  FieldClock::time_point at;
  std::array<uint32_t, constants::kMaxFieldSkillPoints> targets{};
  size_t target_count = 0;
};

struct HekatonPartState {
  int32_t template_id = 0;
  ObjectId mob_id = 0;
  HekatonPartPhase phase;
  std::optional<HekatonCast> cast;
};

struct HekatonRosterRow {
  uint32_t character_id = 0;
  // Captured at entry: the member may be gone when the ranking is built
  std::string name;
  uint8_t world = 0;
  int64_t total_damage = 0;
  int64_t core_damage = 0;
  FieldClock::time_point thrown_until;
};

enum class HekatonStage : uint8_t {
  kFighting,
  // The core died: the next update clears the field and pays the roster
  kWon,
  kCleared,
};

// The server side of CField_Hekaton for one run of 924045006
class HekatonEncounter final : public Encounter {
 public:
  void OnFieldCreated(Field& field) override;
  void OnStart(EncounterContext& context) override;
  void OnMemberLeaving(user::User& user) override;
  void OnUpdate(EncounterContext& context) override;
  void OnUserEnter(EncounterContext& context, uint32_t character_id,
                   int32_t field_id) override;
  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  int32_t field_id) override;
  int64_t AdjustMobDamage(EncounterContext& context, const mob::Mob& mob,
                          int32_t field_id, uint32_t attacker, int64_t amount,
                          mob::MobDamageSource source) override;
  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    int32_t field_id,
                    const mob::MobDamagedEvent& event) override;
  void OnMobSealed(EncounterContext& context, const mob::Mob& mob,
                   int32_t field_id, uint32_t attacker) override;
  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                int32_t field_id, const mob::MobDeathEvent& event) override;
  bool AllowCallSkill(EncounterContext& context, const mob::Mob& mob,
                      int32_t field_id, int32_t skill, int32_t level) override;
  void OnUserFieldSkillHit(EncounterContext& context, uint32_t character_id,
                           int32_t field_id, int32_t skill) override;
  std::optional<EncounterPortalRoute> RouteTransferRequest(
      EncounterContext& context, uint32_t character_id, int32_t field_id,
      int32_t requested_field) override;
  void OnEnd(EncounterContext& context, FieldInstanceEndReason reason) override;

 private:
  [[nodiscard]] HekatonPartState* FindPart(ObjectId mob_id);
  [[nodiscard]] HekatonPartState* FindPartByTemplate(int32_t template_id);
  [[nodiscard]] HekatonRosterRow* FindRoster(uint32_t character_id);
  [[nodiscard]] static Field* ArenaField(const EncounterContext& context);
  [[nodiscard]] static const wz::Portal* RandomStartPortal(
      EncounterContext& context);
  [[nodiscard]] static bool IsHarpooned(const Field& field,
                                        const HekatonPartState& part);

  static void SealPart(EncounterContext& context, HekatonPartState& part);
  void UpdateParts(EncounterContext& context);
  void UpdateCore(EncounterContext& context);
  void SendGauge(EncounterContext& context, bool force);
  void SendRanking(EncounterContext& context, bool force);
  void SendRankingTo(const user::User& user, size_t total,
                     std::span<const size_t> order) const;
  [[nodiscard]] size_t RankingOrder(std::span<size_t> order) const;
  void Win(EncounterContext& context);
  void PayReward(EncounterContext& context) const;
  void DropDebris(EncounterContext& context, const HekatonPartState& part);

  // field_skill.cc
  void UpdateSkills(EncounterContext& context);
  void StartCast(EncounterContext& context, size_t row);
  void FireCast(EncounterContext& context, HekatonPartState& part);
  static void LandLift(EncounterContext& context, const HekatonCast& cast);
  [[nodiscard]] static size_t PickTargets(EncounterContext& context,
                                          std::span<uint32_t> out);
  void NoteSkillCast(int32_t skill, FieldClock::time_point now);
  [[nodiscard]] FieldClock::time_point NextSkillWake() const;

  HekatonStage stage_ = HekatonStage::kFighting;
  std::array<HekatonPartState, constants::kHekatonParts.size()> parts_{};
  HekatonCorePhase core_ = HekatonCoreShielded{};
  int64_t part_hp_ = 0;
  int64_t core_hp_ = 0;
  int64_t reward_pool_ = 0;
  int64_t reward_max_per_member_ = 0;
  int64_t reward_share_percent_ = 0;
  bool reward_paid_ = false;

  std::array<HekatonRosterRow, constants::kMaxHekatonRoster> roster_{};
  size_t roster_size_ = 0;
  std::array<uint32_t, constants::kMaxRankingRows> sent_order_{};
  size_t sent_order_size_ = 0;
  FieldClock::time_point next_ranking_;
  FieldClock::time_point next_gauge_;
  int64_t sent_gauge_percent_ = -1;

  std::array<FieldClock::time_point, constants::kHekatonSkillRows.size()>
      next_cast_{};
  // Per FieldSkill.img id - 1000, until when a CP 111 -7 hit may still arrive
  std::array<FieldClock::time_point, wz::kMaxFieldSkills> hit_until_{};
  FieldClock::time_point debris_until_;
};

[[nodiscard]] bool LoadHekaton(const wz::GameData& data);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_ENCOUNTER_HEKATON_HEKATON_H_
