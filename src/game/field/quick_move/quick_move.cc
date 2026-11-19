#include "game/field/quick_move/quick_move.h"

#include <cstdint>
#include <utility>

#include "game/field/quick_move/quick_move_config.h"
#include "net/packet.h"
#include "util/time.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// CUIQuickMove::CUIQuickMove 0x11AC9A0 lists an entry while ftStart <= now
constexpr int64_t kOpenStartFileTime = 0;
// The client's permanent FILETIME (2079-01-01), the open end of the window
constexpr int64_t kOpenEndFileTime = 150842304000000000;

static_assert(kQuickMoveInfos.size() <= kMaxQuickMoveInfos);

}  // namespace

void QuickMoveInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(qmi_id));
  packet.Encode4(static_cast<uint32_t>(template_id));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(code)));
  packet.Encode4(static_cast<uint32_t>(level_min));
  packet.EncodeStr(message);
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(start, kOpenStartFileTime)));
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(end, kOpenEndFileTime)));
}

bool QuickMoveInfo::IsOpen(const int64_t now_unix_millis) const {
  return (start == 0 || start <= now_unix_millis) &&
         (end == 0 || now_unix_millis <= end);
}

void QuickMoveList::Add(const QuickMoveInfo& info) {
  if (count_ < entries_.size()) {
    entries_[count_++] = &info;
  }
}

const QuickMoveInfo* QuickMoveList::FindByTemplate(
    const int32_t template_id) const {
  for (const QuickMoveInfo* info : entries()) {
    if (info->template_id != 0 && info->template_id == template_id) {
      return info;
    }
  }
  return nullptr;
}

const QuickMoveInfo* QuickMoveList::FindByQmiId(const int32_t qmi_id) const {
  for (const QuickMoveInfo* info : entries()) {
    if (info->qmi_id == qmi_id) {
      return info;
    }
  }
  return nullptr;
}

QuickMoveList QuickMoveInfosFor(const wz::FieldTemplate& field_template,
                                const InstanceId instance,
                                const int64_t now_unix_millis) {
  QuickMoveList list;
  if (instance != kSharedInstance) {
    return list;
  }
  const bool town = field_template.town() != 0;
  for (const QuickMoveInfo& info : kQuickMoveInfos) {
    if ((town || !info.town_only) && info.IsOpen(now_unix_millis)) {
      list.Add(info);
    }
  }
  return list;
}

}  // namespace lonems::game::field
