#ifndef LONEMS_GAME_ANTI_MACRO_ANTI_MACRO_H_
#define LONEMS_GAME_ANTI_MACRO_ANTI_MACRO_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/constants/character/anti_macro_constants.h"
#include "util/rng.h"

namespace lonems::game::anti_macro {

// KMST AntiMacroType. The client tells only 1 and 2 apart from the rest
enum class AntiMacroType : uint8_t {
  kUserRequest = 1,
  kAdminRequest = 2,
  kAutoRequest = 3,
  kFieldRequest = 4,
  kBombRequest = 5,
  kGlobalRequest = 6,
};

// Why a test ended, for the history and the log
enum class AntiMacroEnd : uint8_t {
  kPass,
  kWrong,
  kTimeout,
  kEvade,
  kCancel,
};

[[nodiscard]] std::string_view AntiMacroEndName(AntiMacroEnd end);

// Automatic and field tests respect the cooldown, the field and busy users
enum class AntiMacroGate : uint8_t {
  kForced,
  kChecked,
};

enum class AntiMacroStartResult : uint8_t {
  kStarted,
  kAlreadyOpen,
  kNotInField,
  kCooldown,
  kFieldLimit,
  kBusy,
  kRenderFailed,
};

struct AntiMacroAnswer {
  std::array<char, constants::kAntiMacroMaxAnswerLength> text{};
  uint8_t size = 0;

  [[nodiscard]] std::string_view view() const { return {text.data(), size}; }
};

// One open test. The deadline already holds the latency allowance
struct AntiMacroQuestion {
  AntiMacroAnswer answer;
  AntiMacroType type = AntiMacroType::kAutoRequest;
  // 0 on the first chance, 1 on the second
  uint8_t chance = 0;
  uint8_t refresh_count = 0;
  uint8_t admin_resend_count = 0;
  std::chrono::steady_clock::time_point deadline;
  // CUIAntiMacro::OnButtonClicked 0xE76A0A saves the time left at +28704
  std::chrono::milliseconds client_time_left{0};
  // 0 when the server started it
  uint32_t requester_id = 0;

  [[nodiscard]] bool first() const { return chance == 0; }
};

enum class AntiMacroAnswerResult : uint8_t {
  kPass,
  kSecondChance,
  kFail,
  kTimeout,
};

// A fresh 4-6 character answer from the answer alphabet
[[nodiscard]] AntiMacroAnswer MakeAnswer(util::Rng& random);
// Trimmed, without case, and never longer than the longest answer
[[nodiscard]] bool CheckAnswer(const AntiMacroAnswer& answer,
                               std::string_view text);
// Seeded from the OS once per thread, so answers cannot be replayed
[[nodiscard]] util::Rng& QuestionRandom();

// The test a User holds: none, or one question
class AntiMacro {
 public:
  [[nodiscard]] const std::optional<AntiMacroQuestion>& question() const {
    return question_;
  }
  [[nodiscard]] bool active() const { return question_.has_value(); }

  const AntiMacroQuestion& Begin(AntiMacroType type, uint32_t requester_id,
                                 std::chrono::steady_clock::time_point now,
                                 util::Rng& random);
  // A second chance draws a new answer and keeps the deadline
  [[nodiscard]] AntiMacroAnswerResult Answer(
      std::string_view text, std::chrono::steady_clock::time_point now,
      util::Rng& random);
  // False when no refresh is left or the dialog has no refresh button
  [[nodiscard]] bool Refresh(util::Rng& random);
  // A field change drops the admin dialog, which the server shows again
  [[nodiscard]] bool ResendAdmin(std::chrono::steady_clock::time_point now,
                                 util::Rng& random);
  [[nodiscard]] bool Expired(std::chrono::steady_clock::time_point now) const;
  // Clears the test and returns it
  std::optional<AntiMacroQuestion> End();

 private:
  std::optional<AntiMacroQuestion> question_;
};

}  // namespace lonems::game::anti_macro

#endif  // LONEMS_GAME_ANTI_MACRO_ANTI_MACRO_H_
