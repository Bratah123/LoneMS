#include "game/anti_macro/anti_macro.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <string_view>

#include "game/constants/character/anti_macro_constants.h"
#include "util/ascii.h"
#include "util/rng.h"

namespace lonems::game::anti_macro {

std::string_view AntiMacroEndName(const AntiMacroEnd end) {
  switch (end) {
    case AntiMacroEnd::kPass:
      return "pass";
    case AntiMacroEnd::kWrong:
      return "wrong";
    case AntiMacroEnd::kTimeout:
      return "timeout";
    case AntiMacroEnd::kEvade:
      return "evade";
    case AntiMacroEnd::kCancel:
      return "cancel";
  }
  return "unknown";
}

AntiMacroAnswer MakeAnswer(util::Rng& random) {
  AntiMacroAnswer answer;
  answer.size = static_cast<uint8_t>(
      random.NextInt(constants::kAntiMacroMinAnswerLength,
                     constants::kAntiMacroMaxAnswerLength));
  const auto last =
      static_cast<int32_t>(constants::kAntiMacroAlphabet.size()) - 1;
  for (size_t i = 0; i < answer.size; ++i) {
    answer.text[i] = constants::kAntiMacroAlphabet[static_cast<size_t>(
        random.NextInt(0, last))];
  }
  return answer;
}

bool CheckAnswer(const AntiMacroAnswer& answer, const std::string_view text) {
  const std::string_view trimmed = util::TrimAscii(text);
  return trimmed.size() <= constants::kAntiMacroMaxAnswerLength &&
         util::EqualsIgnoreCase(trimmed, answer.view());
}

util::Rng& QuestionRandom() {
  thread_local util::Rng random{(uint64_t{std::random_device{}()} << 32U) |
                                std::random_device{}()};
  return random;
}

const AntiMacroQuestion& AntiMacro::Begin(
    const AntiMacroType type, const uint32_t requester_id,
    const std::chrono::steady_clock::time_point now, util::Rng& random) {
  question_ = AntiMacroQuestion{
      .answer = MakeAnswer(random),
      .type = type,
      .chance = 0,
      .refresh_count = 0,
      .admin_resend_count = 0,
      .deadline = now + constants::kAntiMacroTime + constants::kAntiMacroGrace,
      .client_time_left = constants::kAntiMacroTime,
      .requester_id = requester_id};
  return *question_;
}

AntiMacroAnswerResult AntiMacro::Answer(
    const std::string_view text,
    const std::chrono::steady_clock::time_point now, util::Rng& random) {
  if (!question_ || now >= question_->deadline) {
    return AntiMacroAnswerResult::kTimeout;
  }
  AntiMacroQuestion& question = *question_;
  if (CheckAnswer(question.answer, text)) {
    return AntiMacroAnswerResult::kPass;
  }
  if (question.chance + 1 >= constants::kAntiMacroChances) {
    return AntiMacroAnswerResult::kFail;
  }
  ++question.chance;
  question.answer = MakeAnswer(random);
  question.client_time_left =
      std::max(std::chrono::milliseconds{0},
               std::chrono::duration_cast<std::chrono::milliseconds>(
                   question.deadline - constants::kAntiMacroGrace - now));
  return AntiMacroAnswerResult::kSecondChance;
}

bool AntiMacro::Refresh(util::Rng& random) {
  if (!question_ || question_->type == AntiMacroType::kAdminRequest ||
      question_->refresh_count >= constants::kAntiMacroMaxRefresh) {
    return false;
  }
  ++question_->refresh_count;
  question_->answer = MakeAnswer(random);
  return true;
}

bool AntiMacro::ResendAdmin(const std::chrono::steady_clock::time_point now,
                            util::Rng& random) {
  if (!question_ || question_->type != AntiMacroType::kAdminRequest) {
    return false;
  }
  question_->answer = MakeAnswer(random);
  if (question_->admin_resend_count < constants::kAntiMacroMaxAdminResend) {
    ++question_->admin_resend_count;
    const std::chrono::milliseconds shown = question_->first()
                                                ? constants::kAntiMacroTime
                                                : question_->client_time_left;
    question_->deadline = now + shown + constants::kAntiMacroGrace;
  }
  return true;
}

bool AntiMacro::Expired(const std::chrono::steady_clock::time_point now) const {
  return question_ && now >= question_->deadline;
}

std::optional<AntiMacroQuestion> AntiMacro::End() {
  std::optional<AntiMacroQuestion> ended = question_;
  question_.reset();
  return ended;
}

}  // namespace lonems::game::anti_macro
