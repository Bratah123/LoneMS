#ifndef LONEMS_GAME_FIELD_MONSTER_PARK_MONSTER_PARK_H_
#define LONEMS_GAME_FIELD_MONSTER_PARK_MONSTER_PARK_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "game/character/character_data.h"
#include "game/constants/instance/monster_park_constants.h"
#include "game/field/party_quest/party_quest.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class Field;
class FieldInstance;

// The tier of a level, null outside every band
[[nodiscard]] const constants::MonsterParkTierInfo* MonsterParkTierOf(
    int32_t level);
[[nodiscard]] const constants::MonsterParkTierInfo* FindMonsterParkTier(
    std::string_view name);
[[nodiscard]] const constants::MonsterParkTierInfo& GetMonsterParkTier(
    constants::MonsterParkTier tier);
[[nodiscard]] const constants::MonsterParkCourseInfo* FindMonsterParkCourse(
    std::string_view slug);
[[nodiscard]] const constants::MonsterParkExtremeInfo* FindMonsterParkExtreme(
    std::string_view slug);
[[nodiscard]] std::string MonsterParkEventName(
    const constants::MonsterParkCourseInfo& course);
[[nodiscard]] std::string MonsterParkEventName(
    const constants::MonsterParkExtremeInfo& extreme);
// The Keynoceros with the highest level not above the course boss
[[nodiscard]] int32_t MonsterParkSpecialMobOf(
    const constants::MonsterParkCourseInfo& course);

[[nodiscard]] int32_t MonsterParkDailyLimit();
[[nodiscard]] int32_t MonsterParkEntriesToday(
    const character::CharacterData& data,
    std::chrono::system_clock::time_point now);
void SetMonsterParkEntries(user::User& user, int32_t count,
                           std::chrono::system_clock::time_point now);
[[nodiscard]] int32_t MonsterParkTicketBuysLeft(
    const character::CharacterData& data,
    std::chrono::system_clock::time_point now);
// One course's final clear: QR 11462, the tier's kill quests, QuestEx 18273
void CountMonsterParkClear(user::User& user,
                           const constants::MonsterParkTierInfo& tier,
                           std::chrono::system_clock::time_point now);

enum class MonsterParkTicketResult : uint8_t {
  kOk,
  kMeso,
  kLimit,
  kFull,
  kPieces,
};
[[nodiscard]] std::string_view MonsterParkTicketResultName(
    MonsterParkTicketResult result);
// Mary: a ticket for mesos, a few a day across the tiers
[[nodiscard]] MonsterParkTicketResult BuyMonsterParkTicket(
    user::User& user, const constants::MonsterParkTierInfo& tier,
    std::chrono::system_clock::time_point now);
// Mary: ten pieces of the tier for its ticket
[[nodiscard]] MonsterParkTicketResult ExchangeMonsterParkTicket(
    user::User& user, const constants::MonsterParkTierInfo& tier);
// Spiegelette: Zebra pieces for one Extreme ticket, once a day
[[nodiscard]] MonsterParkTicketResult ExchangeMonsterParkExtremeTicket(
    user::User& user, std::chrono::system_clock::time_point now);

enum class MonsterParkSummonResult : uint8_t {
  kOk,
  kNotReady,
  kSummoned,
  kNotHere,
};
[[nodiscard]] std::string_view MonsterParkSummonResultName(
    MonsterParkSummonResult result);

struct MonsterParkExtremeProgress {
  int32_t kills = 0;
  int32_t goal = 0;
  bool summoned = false;
};

// Server-only. One run of a course or an Extreme field, one per instance
class MonsterParkRules : public PartyQuestRules {
 public:
  explicit MonsterParkRules(const constants::MonsterParkCourseInfo& course);
  explicit MonsterParkRules(const constants::MonsterParkExtremeInfo& extreme);

  void Configure(const PartyQuestStart& start) override;
  [[nodiscard]] std::optional<std::string> CheckMember(
      const user::User& member) const override;
  void OnAdmitted(const FieldInstance& instance, user::User& user) override;
  void OnUserEntered(const FieldInstance& instance, user::User& user,
                     int32_t field_id) override;
  void OnMobDied(FieldInstance& instance, const InstanceMobDied& mob) override;
  void OnStageCleared(FieldInstance& instance, int32_t stage) override;
  // A locked vault turns the final portal into the way out to the lobby
  [[nodiscard]] StageExit ResolveExit(const FieldInstance& instance,
                                      const StageExit& exit) const override;

  [[nodiscard]] const constants::MonsterParkCourseInfo* course() const {
    return course_;
  }
  [[nodiscard]] const constants::MonsterParkExtremeInfo* extreme() const {
    return extreme_;
  }
  [[nodiscard]] bool vault_unlocked() const { return vault_unlocked_; }
  [[nodiscard]] int32_t special_mob() const { return special_mob_; }
  [[nodiscard]] MonsterParkExtremeProgress extreme_progress() const {
    return {.kills = extreme_kills_,
            .goal = constants::kMonsterParkExtremeBossKills,
            .summoned = boss_summoned_};
  }
  // Keynoceros in the field's stage, once a run. False when it cannot
  bool SpawnSpecialMob(Field& field);
  void UnlockVault(const FieldInstance& instance);
  // Spiegelette 9071007 shows the field's boss at herself
  [[nodiscard]] MonsterParkSummonResult SummonBoss(FieldInstance& instance,
                                                   const user::User& user);

 private:
  [[nodiscard]] int32_t TicketOf() const;
  void EnterStage(const FieldInstance& instance, user::User& user,
                  int32_t stage);
  void OnExtremeMobDied(FieldInstance& instance, const InstanceMobDied& mob);

  const constants::MonsterParkCourseInfo* course_ = nullptr;
  const constants::MonsterParkExtremeInfo* extreme_ = nullptr;
  bool charge_ = true;
  // Stages whose first entry already ran, by 0-based index
  uint32_t entered_stages_ = 0;
  int32_t special_mob_ = 0;
  bool vault_unlocked_ = false;
  int32_t extreme_kills_ = 0;
  bool boss_summoned_ = false;
};

// The rules of the run the user stands in, null outside Monster Park
[[nodiscard]] MonsterParkRules* FindMonsterParkRules(const user::User& user);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_MONSTER_PARK_MONSTER_PARK_H_
