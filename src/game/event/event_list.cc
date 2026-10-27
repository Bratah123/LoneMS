#include "game/event/event_list.h"

#include <chrono>
#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::game::event {

namespace {

void EncodeBool(net::OutPacket& packet, const bool value) {
  packet.Encode1(value ? 1 : 0);
}

void EncodeInt(net::OutPacket& packet, const int32_t value) {
  packet.Encode4(static_cast<uint32_t>(value));
}

}  // namespace

// CWvsContext::MakeEventListImg 0x168C5D0, the AlarmInfo block
void AlarmInfo::Encode(net::OutPacket& packet) const {
  EncodeInt(packet, static_cast<int32_t>(quest_ids.size()));
  for (const std::string_view quest : quest_ids) {
    packet.EncodeStr(quest);
  }
  packet.EncodeStr(tool_tip);
  packet.EncodeStr(resource_path);
  EncodeInt(packet, open_ui_idx);
  EncodeBool(packet, base_icon);
}

// CWvsContext::MakeEventListImg 0x168C5D0, the con block
void EventCondition::Encode(net::OutPacket& packet) const {
  EncodeInt(packet, level_min);
  EncodeInt(packet, level_max);
  EncodeInt(packet, world);
}

// CWvsContext::MakeEventListImg 0x168C5D0, one event node
void EventInfo::Encode(net::OutPacket& packet) const {
  EncodeInt(packet, event_id);
  packet.EncodeStr(name);
  packet.EncodeStr(collect_tip);
  EncodeInt(packet, time_start);
  EncodeInt(packet, time_end);
  EncodeInt(packet, date_start);
  EncodeInt(packet, date_end);
  EncodeInt(packet, open_ui);
  EncodeInt(packet, prior);
  EncodeBool(packet, hot_time_event);
  EncodeBool(packet, exp_event);
  EncodeBool(packet, attend);
  EncodeBool(packet, invisible);
  EncodeBool(packet, continue_event);
  EncodeInt(packet, static_cast<int32_t>(rewards.size()));
  for (const int32_t reward : rewards) {
    EncodeInt(packet, reward);
  }
  EncodeInt(packet, static_cast<int32_t>(quest_ids.size()));
  for (const int32_t quest : quest_ids) {
    EncodeInt(packet, quest);
  }
  EncodeBool(packet, alarm_info.has_value());
  if (alarm_info) {
    alarm_info->Encode(packet);
  }
  EncodeBool(packet, condition.has_value());
  if (condition) {
    condition->Encode(packet);
  }
}

bool EventInfo::IsListed(const int32_t today) const {
  return today <= (date_end == 0 ? kOpenEventDateEnd : date_end);
}

bool EventInfo::IsStarted(const int32_t today) const {
  return date_start <= today;
}

// CWvsContext::MakeEventListImg 0x168C5D0
void EventList::Encode(net::OutPacket& packet, const int32_t today) const {
  packet.EncodeStr(main);
  EncodeBool(packet, max_count.has_value());
  if (max_count) {
    EncodeInt(packet, *max_count);
  }
  EncodeInt(packet, static_cast<int32_t>(notify.size()));
  for (const EventNotify& entry : notify) {
    packet.Encode1(entry.key);
    packet.EncodeStr(entry.text);
  }
  EncodeInt(packet, ListedCount(today));
  for (const EventInfo& info : events) {
    if (info.IsListed(today)) {
      info.Encode(packet);
    }
  }
}

uint16_t EventList::ListedCount(const int32_t today) const {
  uint16_t count = 0;
  for (const EventInfo& info : events) {
    if (info.IsListed(today)) {
      ++count;
    }
  }
  return count;
}

int32_t EventDate(const int64_t unix_millis) {
  const std::chrono::sys_days day = std::chrono::floor<std::chrono::days>(
      std::chrono::sys_time<std::chrono::milliseconds>(
          std::chrono::milliseconds(unix_millis)));
  const std::chrono::year_month_day date(day);
  return (static_cast<int32_t>(date.year()) * 100 +
          static_cast<int32_t>(static_cast<unsigned>(date.month()))) *
             100 +
         static_cast<int32_t>(static_cast<unsigned>(date.day()));
}

}  // namespace lonems::game::event
