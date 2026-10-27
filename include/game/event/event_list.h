#ifndef LONEMS_GAME_EVENT_EVENT_LIST_H_
#define LONEMS_GAME_EVENT_EVENT_LIST_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::game::event {

// CWvsContext::MakeEventListImg 0x168C5D0 leaves out a con value set to -1
inline constexpr int32_t kEventConditionUnset = -1;

// CUIQuestLightBulb::LoadEventListCount 0x119FD60: dateEnd 0 reads 20790101
inline constexpr int32_t kOpenEventDateEnd = 20790101;

// KMST AlarmInfo, the AlarmInfo node of one event
struct AlarmInfo {
  // Quest ids or "first - last" ranges, as in Etc.wz AlarmInfo.img questIDs
  std::span<const std::string_view> quest_ids{};
  std::string_view tool_tip{};
  std::string_view resource_path{};
  int32_t open_ui_idx = 0;
  bool base_icon = false;

  void Encode(net::OutPacket& packet) const;
};

// The con node. Outside it LoadEventListCount does not count the event
struct EventCondition {
  int32_t level_min = kEventConditionUnset;
  int32_t level_max = kEventConditionUnset;
  int32_t world = kEventConditionUnset;

  void Encode(net::OutPacket& packet) const;
};

// KMST EventInfo, one numbered node of the event list image
struct EventInfo {
  // LP 213 keys events by u16, so the id fits one
  uint16_t event_id = 0;
  std::string_view name{};
  std::string_view collect_tip{};
  int32_t time_start = 0;
  int32_t time_end = 0;
  // YYYYMMDD
  int32_t date_start = 0;
  int32_t date_end = 0;
  int32_t open_ui = 0;
  int32_t prior = 0;
  bool hot_time_event = false;
  bool exp_event = false;
  bool attend = false;
  bool invisible = false;
  bool continue_event = false;
  std::span<const int32_t> rewards{};
  std::span<const int32_t> quest_ids{};
  std::optional<AlarmInfo> alarm_info{};
  std::optional<EventCondition> condition{};

  void Encode(net::OutPacket& packet) const;
  // The client drops an event once today passes dateEnd
  [[nodiscard]] bool IsListed(int32_t today) const;
  // The client ignores dateStart, LP 213 hides it until then
  [[nodiscard]] bool IsStarted(int32_t today) const;
};

// One notify/<key> text. The window shows a random one of keys 0 to 99
struct EventNotify {
  uint8_t key = 0;
  std::string_view text;
};

// The image CWvsContext::MakeEventListImg builds into m_pEventListImg
struct EventList {
  std::string_view main;
  std::optional<int32_t> max_count;
  std::span<const EventNotify> notify;
  std::span<const EventInfo> events;

  // Only the events IsListed on today
  void Encode(net::OutPacket& packet, int32_t today) const;
  [[nodiscard]] uint16_t ListedCount(int32_t today) const;
};

// The UTC date the client compares dateStart and dateEnd with, as YYYYMMDD
[[nodiscard]] int32_t EventDate(int64_t unix_millis);

}  // namespace lonems::game::event

#endif  // LONEMS_GAME_EVENT_EVENT_LIST_H_
