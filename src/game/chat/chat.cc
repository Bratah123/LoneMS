#include "game/chat/chat.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <string_view>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::game::chat {

namespace {

// CUser::OnChat 0x145FB80 adds the world name only for cross world chat
constexpr bool kFieldChatShowsWorldName = false;

}  // namespace

bool ChatHelper::TryChat(const std::string_view text, const bool crowded_field,
                         const Clock::time_point now) {
  if (now - muted_time_ < kChatMutedDuration) {
    return false;
  }
  if (now - last_checked_ > kChatRecentResetInterval) {
    last_checked_ = now;
    recent_count_ = 0;
  }
  if (recent_count_ == recent_.size()) {
    std::ranges::rotate(recent_, std::next(recent_.begin()));
    --recent_count_;
  }
  recent_[recent_count_++] = std::hash<std::string_view>{}(text);
  if (recent_count_ == recent_.size() &&
      std::ranges::all_of(
          recent_, [&](const uint64_t line) { return line == recent_[0]; })) {
    muted_time_ = now;
    return false;
  }
  chat_time_stamp_[chat_index_] = now;
  chat_index_ = (chat_index_ + 1) % chat_time_stamp_.size();
  const auto window =
      crowded_field ? kChatSpeedWindowCrowded : kChatSpeedWindow;
  if (now - chat_time_stamp_[chat_index_] < window) {
    muted_time_ = now;
    return false;
  }
  return true;
}

bool UserChat(user::User& user, const std::string_view text,
              const bool only_balloon, const int64_t now_unix_millis,
              const ChatHelper::Clock::time_point now) {
  const field::Field* field = user.field();
  const bool admin = user.account().IsAdminAccount();
  const size_t limit = admin ? kChatStringMaxAdmin : kChatStringMax;
  if (field == nullptr || text.empty() || text.size() > limit ||
      user.account().IsChatBlocked(now_unix_millis)) {
    return false;
  }
  const bool limited =
      field->field_template().field_type() != kIgnoreChatLimitFieldType;
  const bool crowded =
      field->user_pool().users().size() > kChatCrowdedRemoteUserCount + 1;
  if (limited && !user.mutable_chat_helper().TryChat(text, crowded, now)) {
    return false;
  }
  field->user_pool().Broadcast(
      net::packets::user::UserChat(net::packets::user::UserChatMessage{
          .character_id = user.character_id(),
          .admin = admin,
          .text = text,
          .only_balloon = only_balloon,
          .show_world_name = kFieldChatShowsWorldName,
          .world_id = user.character_data().world_id()}));
  return true;
}

bool IsValidSpeakerText(const std::string_view text, const size_t max_length) {
  constexpr unsigned char kFirstPrintable = 0x20;
  if (text.size() > max_length) {
    return false;
  }
  bool blank = true;
  for (const char c : text) {
    const auto byte = static_cast<unsigned char>(c);
    if (byte < kFirstPrintable) {
      return false;
    }
    blank = blank && c == ' ';
  }
  return !blank;
}

std::string_view TrimLineBreaks(std::string_view line) {
  while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
    line.remove_suffix(1);
  }
  return line;
}

}  // namespace lonems::game::chat
