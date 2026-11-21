#include "game/reward_box/reward_box.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/item/reward_box_constants.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::game::reward_box {

namespace {

// 1900-01-01. CUIRewardBox draws "Without limit" for a start at or before it
constexpr int64_t kUnsetRewardBoxFileTime = 94354848000000000;

void EncodeDate(net::OutPacket& packet, const int64_t unix_millis) {
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(unix_millis, kUnsetRewardBoxFileTime)));
}

int64_t DecodeDate(net::InPacket& packet) {
  return util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                            kUnsetRewardBoxFileTime);
}

RewardBoxItem MakeReward(const RewardBoxType type, const RewardBoxGrant& grant,
                         const int64_t now) {
  RewardBoxItem item;
  item.type = type;
  // CUIRewardBox_DrawEntry 0x11B8050 draws an unset start as "Without limit"
  item.date_start =
      grant.date_start == 0 && grant.date_end != 0 ? now : grant.date_start;
  item.date_end = grant.date_end;
  const bool needs_title = !grant.title.empty() ||
                           grant.description.contains(kRewardBoxTitleSeparator);
  if (!needs_title) {
    item.description = grant.description;
    return item;
  }
  const std::string_view title =
      grant.title.empty() ? kRewardBoxBlankTitle : grant.title;
  item.description.reserve(title.size() + 1 + grant.description.size());
  item.description.append(title);
  item.description.push_back(kRewardBoxTitleSeparator);
  item.description.append(grant.description);
  return item;
}

}  // namespace

RewardBoxItem MakeGameItemReward(const int32_t item_id, const int32_t count,
                                 const RewardBoxGrant& grant,
                                 const int64_t now) {
  RewardBoxItem item = MakeReward(RewardBoxType::kGameItem, grant, now);
  item.item_id = item_id;
  item.count = count;
  return item;
}

RewardBoxItem MakeMesoReward(const int32_t meso, const RewardBoxGrant& grant,
                             const int64_t now) {
  RewardBoxItem item = MakeReward(RewardBoxType::kMeso, grant, now);
  item.meso = meso;
  return item;
}

RewardBoxItem MakeExpReward(const int32_t exp, const RewardBoxGrant& grant,
                            const int64_t now) {
  RewardBoxItem item = MakeReward(RewardBoxType::kExp, grant, now);
  item.exp = exp;
  return item;
}

RewardBoxItem MakeMaplePointReward(const int32_t maple_point,
                                   const RewardBoxGrant& grant,
                                   const int64_t now) {
  RewardBoxItem item = MakeReward(RewardBoxType::kMaplePoint, grant, now);
  item.maple_point = maple_point;
  return item;
}

void RewardBoxItem::Encode(net::OutPacket& packet,
                           const uint8_t options) const {
  packet.Encode4(sn);
  if ((options & kRewardBoxDates) != 0) {
    EncodeDate(packet, date_start);
    EncodeDate(packet, date_end);
    packet.Encode8(static_cast<uint64_t>(unknown_date_20));
    packet.Encode8(static_cast<uint64_t>(unknown_date_28));
  }
  if ((options & kRewardBoxUnknownBlock36) != 0) {
    for (const uint32_t value : unknown_36.values) {
      packet.Encode4(value);
    }
    packet.EncodeStr(unknown_36.text_60);
    packet.EncodeStr(unknown_36.text_161);
    packet.EncodeStr(unknown_36.text_212);
  }
  packet.Encode4(std::to_underlying(type));
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(count));
  packet.Encode4(unknown_276);
  packet.Encode8(static_cast<uint64_t>(unknown_280));
  packet.Encode4(unknown_288);
  packet.Encode4(static_cast<uint32_t>(maple_point));
  packet.Encode4(static_cast<uint32_t>(meso));
  packet.Encode4(static_cast<uint32_t>(exp));
  packet.Encode4(unknown_304);
  packet.Encode4(unknown_308);
  packet.EncodeStr(unknown_text_312);
  packet.EncodeStr(unknown_text_413);
  packet.EncodeStr(unknown_text_464);
  if ((options & kRewardBoxDescriptionBuffer) != 0) {
    packet.EncodeStr(description_buffer);
  }
  if ((options & kRewardBoxDescription) != 0) {
    packet.EncodeStr(description);
  }
}

void RewardBoxItem::Decode(net::InPacket& packet, const uint8_t options) {
  sn = packet.Decode4();
  if ((options & kRewardBoxDates) != 0) {
    date_start = DecodeDate(packet);
    date_end = DecodeDate(packet);
    unknown_date_20 = static_cast<int64_t>(packet.Decode8());
    unknown_date_28 = static_cast<int64_t>(packet.Decode8());
  }
  if ((options & kRewardBoxUnknownBlock36) != 0) {
    for (uint32_t& value : unknown_36.values) {
      value = packet.Decode4();
    }
    unknown_36.text_60 = packet.DecodeStr();
    unknown_36.text_161 = packet.DecodeStr();
    unknown_36.text_212 = packet.DecodeStr();
  }
  type = static_cast<RewardBoxType>(packet.Decode4());
  item_id = static_cast<int32_t>(packet.Decode4());
  count = static_cast<int32_t>(packet.Decode4());
  unknown_276 = packet.Decode4();
  unknown_280 = static_cast<int64_t>(packet.Decode8());
  unknown_288 = packet.Decode4();
  maple_point = static_cast<int32_t>(packet.Decode4());
  meso = static_cast<int32_t>(packet.Decode4());
  exp = static_cast<int32_t>(packet.Decode4());
  unknown_304 = packet.Decode4();
  unknown_308 = packet.Decode4();
  unknown_text_312 = packet.DecodeStr();
  unknown_text_413 = packet.DecodeStr();
  unknown_text_464 = packet.DecodeStr();
  if ((options & kRewardBoxDescriptionBuffer) != 0) {
    description_buffer = packet.DecodeStr();
  }
  if ((options & kRewardBoxDescription) != 0) {
    description = packet.DecodeStr();
  }
}

const RewardBoxItem* RewardBox::Find(const uint32_t sn) const {
  const auto found = std::ranges::find(items_, sn, &RewardBoxItem::sn);
  return found == items_.end() ? nullptr : &*found;
}

void RewardBox::Set(std::vector<RewardBoxItem> items) {
  items_ = std::move(items);
  if (items_.size() > constants::kMaxRewardBoxItems) {
    items_.resize(constants::kMaxRewardBoxItems);
  }
}

bool RewardBox::Add(RewardBoxItem item) {
  if (items_.size() >= constants::kMaxRewardBoxItems) {
    return false;
  }
  items_.push_back(std::move(item));
  return true;
}

void RewardBox::Remove(const uint32_t sn) {
  std::erase_if(items_,
                [sn](const RewardBoxItem& item) { return item.sn == sn; });
}

}  // namespace lonems::game::reward_box
