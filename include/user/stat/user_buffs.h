#ifndef LONEMS_USER_STAT_USER_BUFFS_H_
#define LONEMS_USER_STAT_USER_BUFFS_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/item/item_use.h"
#include "game/skill/skill_event.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/mob_skill_victim_state.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserBuffs {
 public:
  explicit UserBuffs(User& user, game::stat::TemporaryStats temporary_stats);
  UserBuffs(const UserBuffs&) = delete;
  UserBuffs& operator=(const UserBuffs&) = delete;
  UserBuffs(UserBuffs&&) = delete;
  UserBuffs& operator=(UserBuffs&&) = delete;
  ~UserBuffs() = default;
  struct PendingTemporaryStatExpiry {
    game::skill::TemporaryStatEndWatch ended;
    game::stat::CharacterTemporaryStatFlag flag;
  };
  // CP 255 kUserCalcDamageStatSetRequest
  void OnCalcDamageStatSetRequest();
  // SetField kStatChanged (0xCF6E3C), checked before the first attack
  void RunSetFieldStatEvents();
  void FinishTemporaryStatExpiry();
  // Drops a mob skill's victim state once its temporary stat is gone
  void ForgetEndedMobSkillVictimStates();
  // CP 224 from CWvsContext::CheckDotHeal 0x16D9BC0, no answer of its own
  void OnDotHealRequest(uint64_t flag, uint32_t units,
                        std::chrono::steady_clock::time_point now);
  // A riding field's vehicle skill as CTS RideVehicle, unless already riding
  void ApplyRidingField(int32_t skill_id);
  void ClearRidingField();
  [[nodiscard]] int32_t riding_field_skill() const {
    return riding_field_skill_;
  }
  [[nodiscard]] const std::optional<LapidificationState>& lapidification()
      const {
    return lapidification_;
  }
  void set_lapidification(const std::optional<LapidificationState>& state) {
    lapidification_ = state;
  }
  [[nodiscard]] const std::optional<VenomSnakeState>& venom_snake() const {
    return venom_snake_;
  }
  void set_venom_snake(const std::optional<VenomSnakeState>& state) {
    venom_snake_ = state;
  }
  [[nodiscard]] const std::optional<UserBombState>& user_bomb() const {
    return user_bomb_;
  }
  void set_user_bomb(const std::optional<UserBombState>& state) {
    user_bomb_ = state;
  }
  [[nodiscard]] const game::stat::TemporaryStats& temporary_stats() const {
    return temporary_stats_;
  }
  // A migration carries them: SetField never clears the client's buffs
  [[nodiscard]] game::stat::TemporaryStats TakeTemporaryStats() {
    return std::exchange(temporary_stats_, {});
  }
  void set_temporary_stats(game::stat::TemporaryStats temporary_stats) {
    temporary_stats_ = std::move(temporary_stats);
  }
  // LP 45 to the user, LP 551 to the field for the stats others see
  void SetTemporaryStat(std::span<const game::stat::TemporaryStatEntry> stats);
  // LP 45 alone, for a change of a remote stat the field's view lacks
  void SetTemporaryStatLocal(
      std::span<const game::stat::TemporaryStatEntry> stats);
  // A change the client already made to its own stats: no LP 45 at all
  void MirrorTemporaryStat(
      std::span<const game::stat::TemporaryStatEntry> stats);
  // Ends every stat the skill set: LP 46, and LP 552 to the field
  void ResetTemporaryStat(int32_t reason);
  // Ends every entry of one stat, whatever its reason: LP 46 and LP 552
  void ResetTemporaryStatByStat(game::stat::CharacterTemporaryStat stat);
  // Mob skill 127 ends each skill entry not marked notRemoved. Reasons counted
  size_t ResetPlayerSkillTemporaryStats();
  // The last CP 111 -4 poison tick, which the client sends every 1000 ms
  [[nodiscard]] std::chrono::steady_clock::time_point last_poison_tick() const {
    return last_poison_tick_;
  }
  void set_last_poison_tick(const std::chrono::steady_clock::time_point at) {
    last_poison_tick_ = at;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point last_dark_tornado_tick()
      const {
    return last_dark_tornado_tick_;
  }
  void set_last_dark_tornado_tick(
      const std::chrono::steady_clock::time_point at) {
    last_dark_tornado_tick_ = at;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point last_fire_bomb_tick()
      const {
    return last_fire_bomb_tick_;
  }
  void set_last_fire_bomb_tick(const std::chrono::steady_clock::time_point at) {
    last_fire_bomb_tick_ = at;
  }
  // A timed CP 160 item: one entry per stat with reason -item_id, one LP 45
  void ApplyItemBuff(const game::item::ItemBuffEffect& effect, int32_t item_id,
                     std::chrono::steady_clock::time_point now);
  // Ends the item's buff, which the client asks for with no reply
  void CancelItemBuff(int32_t item_id);
  // Dice (155) with its 22 values, which ride in the same LP 45
  void SetDice(const game::stat::TemporaryStatEntry& entry,
               const game::stat::DiceInfo& info);
  // StopForceAtomInfo (254) with its blade state, in the same LP 45 / 551
  void SetStopForceAtom(const game::stat::TemporaryStatEntry& entry,
                        const game::stat::StopForceAtom& atom);
  // Sends the Larkness LP 649, which the next LP 45 resends
  void SetLarknessState(const game::stat::LarknessState& state);
  // CP 421's answer: sets or resets MobZoneState when the set changed
  void SetMobZoneState(uint32_t mob_id, bool in);
  // Field tick: heals Regen, then ends the stats whose time ran out
  void UpdateTemporaryStats(std::chrono::steady_clock::time_point now);
  // CP 243 kUserTemporaryStatUpdateRequest
  void CheckTemporaryStatDuration();
  void MountRidingField();
  void SendTemporaryStatReset(
      const game::stat::CharacterTemporaryStatFlag& flag);
  // LP 45 of stats just set, LP 551 too when to_field
  void SendTemporaryStatSet(const game::stat::CharacterTemporaryStatFlag& flag,
                            bool to_field, bool validate = true);
  // The plain resets of User::OnLeaveField
  void OnLeaveField();

  [[nodiscard]] bool& mutable_in_set_field_stat_events() {
    return in_set_field_stat_events_;
  }
  [[nodiscard]] std::optional<LapidificationState>& mutable_lapidification() {
    return lapidification_;
  }
  [[nodiscard]] std::unique_ptr<PendingTemporaryStatExpiry>&
  mutable_pending_temporary_stat_expiry() {
    return pending_temporary_stat_expiry_;
  }
  [[nodiscard]] const bool& riding_field_mounted() const {
    return riding_field_mounted_;
  }
  [[nodiscard]] int32_t& mutable_riding_field_skill() {
    return riding_field_skill_;
  }
  [[nodiscard]] game::stat::TemporaryStats& mutable_temporary_stats() {
    return temporary_stats_;
  }

 private:
  User& user_;
  // Queues the CP 255 an LP 45 or LP 46 with this flag makes the client send
  void ExpectCalcDamageStatSet(
      const game::stat::CharacterTemporaryStatFlag& flag);
  void HealRegen(const game::stat::TemporaryStatEntry& regen,
                 std::chrono::steady_clock::time_point now);
  std::optional<LapidificationState> lapidification_;
  std::optional<VenomSnakeState> venom_snake_;
  std::optional<UserBombState> user_bomb_;
  game::stat::TemporaryStats temporary_stats_;
  std::unique_ptr<PendingTemporaryStatExpiry> pending_temporary_stat_expiry_;
  std::chrono::steady_clock::time_point next_regen_heal_;
  // The DotHealHPPerSecond units CP 224 was paid since the stat's start
  struct DotHealPaid {
    std::chrono::steady_clock::time_point start;
    std::chrono::steady_clock::time_point floor;
    int64_t units = 0;
  };
  DotHealPaid dot_heal_paid_;
  // A migrated heal counts from here, the client recounts from its own start
  std::chrono::steady_clock::time_point dot_heal_floor_ =
      std::chrono::steady_clock::now();
  // Set while RunSetFieldStatEvents runs its hooks
  bool in_set_field_stat_events_ = false;
  int32_t riding_field_skill_ = 0;
  bool riding_field_mounted_ = false;
  std::chrono::steady_clock::time_point last_poison_tick_;
  std::chrono::steady_clock::time_point last_dark_tornado_tick_;
  std::chrono::steady_clock::time_point last_fire_bomb_tick_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_STAT_USER_BUFFS_H_
