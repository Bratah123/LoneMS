#ifndef LONEMS_GAME_CHAT_CHAT_H_
#define LONEMS_GAME_CHAT_CHAT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::chat {

// KMST CHAT_STRING_MAX, the chat input limit (not traced in v162.4)
inline constexpr size_t kChatStringMax = 70;
// KMST CHAT_STRING_MAX_ADMIN, the limit for an admin account
inline constexpr size_t kChatStringMaxAdmin = 256;

// CChatHelper::TryChat 0x5FBBFF refuses every line this long after a flood
inline constexpr std::chrono::milliseconds kChatMutedDuration{2800};
// CChatHelper::TryChat 0x5FBD2D clears m_asRecent after this long
inline constexpr std::chrono::milliseconds kChatRecentResetInterval{30000};
// CChatHelper::TryChat 0x5FBD77 mutes when the last 4 lines are the same
inline constexpr size_t kChatRecentCount = 4;
// CChatHelper m_dwChatTimeStamp, the last 4 line times (0x5FBE2A)
inline constexpr size_t kChatTimeStampCount = 4;
// CChatHelper::TryChat 0x5FBE3F: 4 lines inside this window mute
inline constexpr std::chrono::milliseconds kChatSpeedWindow{2000};
// CChatHelper::TryChat 0x5FBE4E doubles the window in a crowded field
inline constexpr std::chrono::milliseconds kChatSpeedWindowCrowded{4000};
// CChatHelper::TryChat 0x5FBE48 CUserPool::GetRemoteUserCount above 80
inline constexpr size_t kChatCrowdedRemoteUserCount = 80;
// is_ignore_chat_limit_field: FIELDTYPE_TYPINGGAME skips TryChat (0x5FBBCD)
inline constexpr int32_t kIgnoreChatLimitFieldType = 87;

// 0x16B4700 case 34 input limit, CUser::OnADBoard 0x1433F50 cuts at it
inline constexpr size_t kADBoardMaxLength = 40;

// MEGAPHONE_USE_LEVEL_LIMIT: 0x16B4700 refuses level 10 and below (4528)
inline constexpr uint8_t kMegaphoneUseLevelLimit = 10;
// SPEAKER_WORLD_MAX_LENGTH, every megaphone edit's limit (StringPool 316)
inline constexpr size_t kSpeakerMaxLength = 60;
// CSpeakerWorldDlgEx sends 1 to 3 lines (0x16B4700 case 61)
inline constexpr size_t kArtSpeakerWorldMaxLines = 3;
// CUIAvatarMegaphone::GetText 0xE77BA0 splits its edit into 4 lines
inline constexpr size_t kAvatarMegaphoneLines = 4;
// CUIAvatarMegaphone 0xE77680 CCtrlMLEdit parameter 97, read as its limit
inline constexpr size_t kAvatarMegaphoneMaxLength = 97;
// How long one avatar megaphone holds its world's slot
inline constexpr std::chrono::seconds kAvatarMegaphoneShowTime{10};
// OnAvatarMegaphoneRes 117: StringPool 4768, a line past 15 seconds
inline constexpr std::chrono::seconds kAvatarMegaphoneMaxWait{15};
// 0x16B4700 case 16 SetUtilDlgEx_INPUT_STR: the weather message limit
inline constexpr size_t kWeatherMessageMaxLength = 35;

// CChatHelper: the client's flood rules for one user, applied again here
class ChatHelper {
 public:
  using Clock = std::chrono::steady_clock;

  // CChatHelper::TryChat 0x5FBB60. False drops the line
  [[nodiscard]] bool TryChat(std::string_view text, bool crowded_field,
                             Clock::time_point now);

 private:
  Clock::time_point last_checked_;
  Clock::time_point muted_time_;
  std::array<uint64_t, kChatRecentCount> recent_{};
  size_t recent_count_ = 0;
  std::array<Clock::time_point, kChatTimeStampCount> chat_time_stamp_{};
  size_t chat_index_ = 0;
};

// CP 113: LP 440 to the user's field and the speaker. False when refused
[[nodiscard]] bool UserChat(user::User& user, std::string_view text,
                            bool only_balloon, int64_t now_unix_millis,
                            ChatHelper::Clock::time_point now);

// A megaphone line: at most max_length, no control characters, not blank
[[nodiscard]] bool IsValidSpeakerText(std::string_view text,
                                      size_t max_length = kSpeakerMaxLength);

// CUIAvatarMegaphone::GetText 0xE77BA0 keeps the edit's line break per line
[[nodiscard]] std::string_view TrimLineBreaks(std::string_view line);

}  // namespace lonems::game::chat

#endif  // LONEMS_GAME_CHAT_CHAT_H_
