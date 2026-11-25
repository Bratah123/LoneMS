#ifndef LONEMS_GAME_FIELD_STAR_PLANET_RHYTHM_GAME_JP_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_RHYTHM_GAME_JP_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/field/star_planet/star_planet_run.h"
#include "net/packets/field/rhythm_game_jp_packet.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field::star_planet {

// UIMiniGame_JP.img/starStepGame/FieldUI/UserSlot slot0-4
inline constexpr size_t kStarStepSeats = 5;
// Notes step 63 px from StepUI origin_note x 106 in the 634 px backgrnd
inline constexpr size_t kStarStepMaxNotes = 8;

// CUIRhythmGameJp::SendNoteInput 0x131D890
struct RhythmGameJpNoteInput {
  uint32_t sequence_id = 0;
  bool success = false;
  bool timeout = false;
  uint8_t count = 0;
  std::array<uint8_t, kStarStepMaxNotes> keys{};
};

// fieldType 1022, Star Step: 2-5 players type the shown keys, step by step
class RhythmGameJpRun final : public StarPlanetRun {
 public:
  explicit RhythmGameJpRun(StarPlanetRunStart start);

  // CP 812
  void OnSequenceRequest(FieldInstance& instance, user::User& user,
                         uint32_t sequence_id);
  // CP 813
  void OnNoteInput(FieldInstance& instance, user::User& user,
                   const RhythmGameJpNoteInput& input);
  // False when no LP 987 reached the sender, whose request stays locked
  bool OnEmotion(FieldInstance& instance, const user::User& user,
                 int32_t emotion);

 protected:
  void OnRunStart(FieldInstance& instance) override;
  void OnMemberEnter(FieldInstance& instance, user::User& user) override;
  void OnAllEntered(FieldInstance& instance) override;
  void OnMemberGone(FieldInstance& instance, uint32_t character_id) override;
  void OnGameTimer(FieldInstance& instance, std::string_view name) override;
  void OnTimeLimit(FieldInstance& instance) override;

 private:
  enum class Phase : uint8_t {
    kEntering,
    kPlaying,
    kResult,
  };

  enum class SeatTurn : uint8_t {
    kIdle,
    // turn_id is the id the next CP 812 must carry
    kAwaitRequest,
    // turn_id is the id the next CP 813 must carry
    kSequenceOpen,
  };

  enum class SequenceOutcome : uint8_t {
    kClear,
    kFail,
    kTimeout,
  };

  struct Seat {
    uint32_t character_id = 0;
    // LP 985 join went to the field, so the clients hold its record
    bool joined = false;
    // Sequences cleared: the score
    int32_t step = 0;
    SeatTurn turn = SeatTurn::kIdle;
    uint32_t turn_id = 0;
    uint32_t last_sequence = 0;
    int32_t limit_ms = 0;
    FieldClock::time_point sequence_sent;
    FieldClock::time_point outcome_sent;
    SequenceOutcome last_outcome = SequenceOutcome::kClear;
    std::optional<FieldClock::time_point> last_emotion;
    uint8_t note_count = 0;
    std::array<net::packets::rhythm_game_jp::RhythmGameJpNote,
               kStarStepMaxNotes>
        notes{};
  };

  [[nodiscard]] Seat* FindSeat(uint32_t character_id);
  // The seat of a member who entered and has not left
  [[nodiscard]] Seat* PlayingSeat(uint32_t character_id);
  [[nodiscard]] Field* Arena(const FieldInstance& instance) const;
  [[nodiscard]] net::packets::rhythm_game_jp::RhythmGameJpParticipant
  MakeParticipant(const FieldInstance& instance, const user::User& user,
                  const Seat& seat) const;
  void SendParticipant(
      FieldInstance& instance, const user::User& user, const Seat& seat,
      net::packets::rhythm_game_jp::RhythmGameJpParticipantMode mode,
      const user::User* except) const;
  [[nodiscard]] int32_t MinimumPlayers() const;
  [[nodiscard]] static SequenceOutcome Judge(const Seat& seat,
                                             const RhythmGameJpNoteInput& input,
                                             FieldClock::time_point now);
  void Finish(FieldInstance& instance);

  util::Rng rng_;
  Phase phase_ = Phase::kEntering;
  // A present member cleared a step, so the game counts
  bool counted_ = false;
  std::string_view song_;
  std::array<Seat, kStarStepSeats> seats_{};
};

// The open Star Step run of the user's field, else null
[[nodiscard]] RhythmGameJpRun* RhythmGameJpRunOf(const user::User& user);

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_RHYTHM_GAME_JP_H_
