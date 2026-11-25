#include "user/anti_macro/user_anti_macro.h"

#include <chrono>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/anti_macro/anti_macro_image.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/character/anti_macro_constants.h"
#include "game/field/field.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/anti_macro_packet.h"
#include "server/server_settings.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"

namespace lonems::user {

game::anti_macro::AntiMacroStartResult UserAntiMacro::StartAntiMacro(
    const game::anti_macro::AntiMacroType type, const uint32_t requester_id,
    const game::anti_macro::AntiMacroGate gate,
    const std::chrono::steady_clock::time_point now) {
  using game::anti_macro::AntiMacroStartResult;
  if (anti_macro_.active()) {
    return AntiMacroStartResult::kAlreadyOpen;
  }
  if (!user_.in_field()) {
    return AntiMacroStartResult::kNotInField;
  }
  if (gate == game::anti_macro::AntiMacroGate::kChecked) {
    const int64_t last_at = user_.character_data().ex().anti_macro_last_at;
    const int64_t cooldown =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            game::constants::kAntiMacroCooldown)
            .count();
    if (last_at != 0 && util::NowUnixMillis() - last_at < cooldown) {
      return AntiMacroStartResult::kCooldown;
    }
    if ((static_cast<uint32_t>(user_.field()->field_template().field_limit()) &
         static_cast<uint32_t>(game::constants::kFieldOptAntiMacroLimit)) !=
        0) {
      return AntiMacroStartResult::kFieldLimit;
    }
    if (user_.Busy({UserActivity::kConversation, UserActivity::kShop,
                    UserActivity::kTrunk, UserActivity::kMiniRoom,
                    UserActivity::kDirectionMode,
                    UserActivity::kInGameDirectionMode})) {
      return AntiMacroStartResult::kBusy;
    }
  }
  anti_macro_.Begin(type, requester_id, now,
                    game::anti_macro::QuestionRandom());
  if (!SendAntiMacroQuestion()) {
    static_cast<void>(anti_macro_.End());
    return AntiMacroStartResult::kRenderFailed;
  }
  util::LogInfo("[AntiMacro] start character={} type={} requester={}",
                user_.character_id(), std::to_underlying(type), requester_id);
  return AntiMacroStartResult::kStarted;
}

bool UserAntiMacro::SendAntiMacroQuestion() {
  const std::optional<game::anti_macro::AntiMacroQuestion>& question =
      anti_macro_.question();
  if (!question) {
    return false;
  }
  std::vector<uint8_t> jpeg;
  if (!game::anti_macro::RenderQuestion(
          question->answer.view(), game::anti_macro::QuestionRandom(), jpeg)) {
    util::LogError("[AntiMacro] character={} picture render failed",
                   user_.character_id());
    return false;
  }
  user_.socket().SendPacket(
      net::packets::wvs_context::AntiMacroQuestion(*question, jpeg));
  return true;
}

void UserAntiMacro::AnswerAntiMacro(
    const std::string_view text,
    const std::chrono::steady_clock::time_point now) {
  using game::anti_macro::AntiMacroAnswerResult;
  if (!anti_macro_.active()) {
    util::LogDebug("[AntiMacro] {} answer with no open test dropped",
                   user_.character_id());
    return;
  }
  switch (anti_macro_.Answer(text, now, game::anti_macro::QuestionRandom())) {
    case AntiMacroAnswerResult::kPass:
      EndAntiMacro(game::anti_macro::AntiMacroEnd::kPass);
      return;
    case AntiMacroAnswerResult::kSecondChance:
      if (!SendAntiMacroQuestion()) {
        EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
      }
      return;
    case AntiMacroAnswerResult::kFail:
      EndAntiMacro(game::anti_macro::AntiMacroEnd::kWrong);
      return;
    case AntiMacroAnswerResult::kTimeout:
      UpdateAntiMacro(now);
      return;
  }
}

void UserAntiMacro::RefreshAntiMacro() {
  if (!anti_macro_.Refresh(game::anti_macro::QuestionRandom())) {
    util::LogDebug("[AntiMacro] {} refresh dropped: no test or none left",
                   user_.character_id());
    return;
  }
  if (!SendAntiMacroQuestion()) {
    EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
  }
}

bool UserAntiMacro::CancelAntiMacro() {
  if (!anti_macro_.active()) {
    return false;
  }
  EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
  return true;
}

void UserAntiMacro::UpdateAntiMacro(
    const std::chrono::steady_clock::time_point now) {
  if (!anti_macro_.Expired(now)) {
    return;
  }
  EndAntiMacro(game::anti_macro::AntiMacroEnd::kTimeout);
  if (game::constants::kAntiMacroDisconnectOnTimeout) {
    user_.socket().Close();
  }
}

void UserAntiMacro::ResendAdminAntiMacro(
    const std::chrono::steady_clock::time_point now) {
  if (anti_macro_.ResendAdmin(now, game::anti_macro::QuestionRandom()) &&
      !SendAntiMacroQuestion()) {
    EndAntiMacro(game::anti_macro::AntiMacroEnd::kCancel);
  }
}

void UserAntiMacro::EvadeAntiMacro() {
  if (anti_macro_.active()) {
    EndAntiMacro(game::anti_macro::AntiMacroEnd::kEvade);
  }
}

void UserAntiMacro::DropAntiMacro() {
  if (const std::optional<game::anti_macro::AntiMacroQuestion> dropped =
          anti_macro_.End()) {
    util::LogInfo("[AntiMacro] dropped character={} type={}",
                  user_.character_id(), std::to_underlying(dropped->type));
  }
}

void UserAntiMacro::EndAntiMacro(const game::anti_macro::AntiMacroEnd end) {
  using game::anti_macro::AntiMacroEnd;
  using net::packets::wvs_context::AntiMacroResultType;
  const std::optional<game::anti_macro::AntiMacroQuestion> ended =
      anti_macro_.End();
  if (!ended) {
    return;
  }
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  const bool counted = end != AntiMacroEnd::kCancel;
  const bool passed =
      end == AntiMacroEnd::kPass || end == AntiMacroEnd::kCancel;
  if (counted) {
    if (passed) {
      ++ex.anti_macro_pass_count;
    } else {
      ++ex.anti_macro_fail_count;
    }
    ex.anti_macro_last_at = util::NowUnixMillis();
    user_.MarkDirty();
  }
  if (end != AntiMacroEnd::kEvade) {
    user_.socket().SendPacket(net::packets::wvs_context::AntiMacroEnd(
        passed ? AntiMacroResultType::kResSuccess
               : AntiMacroResultType::kResFail,
        ended->type));
  }
  const std::string_view reason = game::anti_macro::AntiMacroEndName(end);
  const std::string& name =
      user_.character_data().character_stat().character_name;
  if (passed) {
    util::LogInfo("[AntiMacro] {} character={} name={} passes={}", reason,
                  user_.character_id(), name, ex.anti_macro_pass_count);
  } else {
    util::LogWarn("[AntiMacro] fail character={} name={} reason={} fails={}",
                  user_.character_id(), name, reason, ex.anti_macro_fail_count);
  }
  if (ended->requester_id != 0 && user_.world_notifier() != nullptr) {
    user_.world_notifier()->OnAntiMacroEnded(user_, ended->requester_id, end);
  }
}

void UserAntiMacro::CountAntiMacroKills(const int32_t count) {
  const int32_t auto_kills = server::GetServerSettings().anti_macro_auto_kills;
  if (auto_kills <= 0 || anti_macro_.active()) {
    return;
  }
  if (anti_macro_kills_left_ <= 0) {
    anti_macro_kills_left_ =
        game::anti_macro::QuestionRandom().NextInt(auto_kills, auto_kills * 2);
  }
  anti_macro_kills_left_ -= count;
  if (anti_macro_kills_left_ > 0) {
    return;
  }
  static_cast<void>(
      StartAntiMacro(game::anti_macro::AntiMacroType::kAutoRequest, 0,
                     game::anti_macro::AntiMacroGate::kChecked,
                     std::chrono::steady_clock::now()));
}

UserAntiMacro::UserAntiMacro(User& user) : user_(user) {}

}  // namespace lonems::user
