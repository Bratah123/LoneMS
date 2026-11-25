#ifndef LONEMS_GAME_FIELD_STAR_PLANET_TYPING_GAME_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_TYPING_GAME_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/field/field_instance.h"
#include "game/field/object_slots.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/mob/mob.h"
#include "net/packet.h"
#include "net/packets/field/typing_game_packet.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::field::star_planet {

// CP 778 text longer than the longest word is dropped before the compare
inline constexpr size_t kTypingWordMaxLength = 12;
inline constexpr size_t kTypingMaxLiveWords = 24;
// Effect/EventEffect.img/typingDefense has balloon_1 to balloon_3
inline constexpr size_t kTypingMaxPlayers = 3;
// Portals east00 to east02 of 341005000 and 341006000
inline constexpr size_t kTypingLaneCount = 3;

enum class TypingWordKind : uint8_t {
  kNormal,
  // Scores double and costs more when it gets through
  kSpecial,
  // Heals the one who types it
  kPotion,
  // Takes several correct answers, a new text after each
  kMultiHit,
};

// fieldType 87: Attack! (solo, waves, a score) and Mayhem! (three colours)
class TypingGameRun final : public StarPlanetRun {
 public:
  explicit TypingGameRun(StarPlanetRunStart start);

  // CP 778
  void OnCheckMsg(FieldInstance& instance, user::User& user, ObjectId mob_id,
                  std::string_view text);
  // Repeated every frame while the mob is past west00
  void OnWordMobAttack(FieldInstance& instance, user::User& user,
                       ObjectId mob_id);
  // CP 781
  void OnSkillAttack(FieldInstance& instance, user::User& user,
                     net::packets::typing_game::TypingSkillType skill);
  // A forfeit while the game runs
  void OnFieldOut(FieldInstance& instance, user::User& user);
  void OnMobDie(FieldInstance& instance, const InstanceMobDied& mob) override;

 protected:
  void OnRunStart(FieldInstance& instance) override;
  void OnMemberEnter(FieldInstance& instance, user::User& user) override;
  void OnAllEntered(FieldInstance& instance) override;
  void OnMemberGone(FieldInstance& instance, uint32_t character_id) override;
  void OnGameTimer(FieldInstance& instance, std::string_view name) override;
  void OnTimeLimit(FieldInstance& instance) override;

 private:
  enum class Phase : uint8_t {
    kWaiting,
    kStarting,
    kPlaying,
    kDone,
  };

  struct LanePoint {
    int32_t x = 0;
    int32_t y = 0;
  };

  struct Player {
    uint32_t character_id = 0;
    // The balloon colour of the player's words, 0 in solo
    int32_t target_index = 0;
    int32_t hp = 0;
    int32_t score = 0;
    bool present = false;
    bool out = false;
    // 1 for the first knocked out
    int32_t out_order = 0;
    uint32_t used_skills = 0;
    FieldClock::time_point check_window;
    int32_t checks_in_window = 0;
  };

  struct Word {
    ObjectId mob_id = 0;
    TypingWordKind kind = TypingWordKind::kNormal;
    int32_t hp = 1;
    int32_t target_index = 0;
    size_t text_index = 0;
    FieldClock::time_point spawned;
  };

  [[nodiscard]] bool team() const;
  [[nodiscard]] Field* Arena(const FieldInstance& instance) const;
  [[nodiscard]] Player* FindPlayer(uint32_t character_id);
  [[nodiscard]] Word* FindWord(ObjectId mob_id);
  [[nodiscard]] std::string_view TextOf(const Word& word) const;
  [[nodiscard]] size_t AliveCount() const;
  void Broadcast(const FieldInstance& instance,
                 const net::OutPacket& packet) const;
  void SendScore(const FieldInstance& instance, const Player& player,
                 ObjectId removed_mob) const;
  [[nodiscard]] bool LoadLanes(const Field& arena);
  void Tick(FieldInstance& instance, FieldClock::time_point now);
  void StartWave(FieldInstance& instance, FieldClock::time_point now);
  void SpawnWord(FieldInstance& instance, Field& arena,
                 FieldClock::time_point now);
  [[nodiscard]] bool PickText(size_t& text_index);
  void ForgetWord(size_t index);
  void RemoveWord(Field& arena, ObjectId mob_id, mob::MobLeaveType leave,
                  FieldClock::time_point now);
  void RemoveWordsOf(FieldInstance& instance, int32_t target_index, bool bomb,
                     FieldClock::time_point now);
  void PassWord(FieldInstance& instance, ObjectId mob_id,
                FieldClock::time_point now);
  void Damage(FieldInstance& instance, Player& player, int32_t amount,
              FieldClock::time_point now);
  void KnockOut(FieldInstance& instance, Player& player,
                FieldClock::time_point now);
  void CheckEnd(FieldInstance& instance, FieldClock::time_point now);
  void Place();
  void Finish(FieldInstance& instance, bool cleared,
              FieldClock::time_point now);
  void ArmTick(FieldInstance& instance, FieldClock::time_point now);

  util::Rng rng_;
  Phase phase_ = Phase::kWaiting;
  std::array<Player, kTypingMaxPlayers> players_{};
  size_t player_count_ = 0;
  std::array<Word, kTypingMaxLiveWords> words_{};
  size_t word_count_ = 0;
  std::array<LanePoint, kTypingLaneCount> lanes_{};
  int32_t pass_x_ = 0;
  int32_t wave_ = 0;
  int32_t words_to_spawn_ = 0;
  int32_t knocked_out_ = 0;
  FieldClock::time_point phase_end_;
  FieldClock::time_point next_spawn_;
  FieldClock::time_point play_end_;
  FieldClock::time_point next_wave_;
};

// The open typing run of the user's field, else null
[[nodiscard]] TypingGameRun* TypingGameRunOf(const user::User& user);

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_TYPING_GAME_H_
