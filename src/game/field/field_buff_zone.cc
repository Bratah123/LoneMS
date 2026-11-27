#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/item/item_use.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_item_use.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kBuffZoneFootholdSlack = 8;

[[nodiscard]] bool IsInstantBuffZoneItem(const wz::ItemTemplate& item) {
  return (item.spec_hp() != 0 || item.spec_mp() != 0) && item.spec_time() == 0;
}

[[nodiscard]] bool IsInBuffZone(const wz::BuffZoneInfo& zone, const int32_t x,
                                const int32_t y) {
  return x >= std::min(zone.x1, zone.x2) && x <= std::max(zone.x1, zone.x2) &&
         y >= std::min(zone.y1, zone.y2) &&
         y <= std::max(zone.y1, zone.y2) + kBuffZoneFootholdSlack;
}

[[nodiscard]] std::optional<item::ItemBuffEffect> MakeTimedBuffZoneEffect(
    const wz::ItemTemplate& item, const wz::BuffZoneInfo& zone,
    const int32_t field_id) {
  if (item.spec_time() <= 0) {
    return std::nullopt;
  }
  item::StatChangeEffect effect = item::GetStatChangeEffect(item);
  if (effect.buff.empty() || effect.RefusedWhole() ||
      !effect.buff.AllowsField(field_id)) {
    return std::nullopt;
  }
  if (zone.duration > 0) {
    effect.buff.duration_ms =
        util::ClampToInt32(int64_t{zone.duration} * util::kMillisPerSecond);
  }
  return effect.buff;
}

}

void Field::UpdateBuffZones(const FieldClock::time_point now) {
  const std::span<const wz::BuffZoneInfo> zones = field_template_->buff_zones();
  if (zones.empty() || instance_ == nullptr) {
    return;
  }
  if (user_pool_.empty()) {
    next_buff_zone_.fill(std::nullopt);
    return;
  }
  for (size_t index = 0; index < zones.size(); ++index) {
    const wz::BuffZoneInfo& zone = zones[index];
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(zone.item_id);
    if (zone.interval_seconds <= 0 || item == nullptr ||
        (item->spec_time() <= 0 && !IsInstantBuffZoneItem(*item))) {
      continue;
    }
    std::optional<FieldClock::time_point>& next = next_buff_zone_[index];
    const std::chrono::seconds interval(zone.interval_seconds);
    if (!next) {
      next = now + interval;
      continue;
    }
    if (now < *next) {
      continue;
    }
    next = now + interval;
    const std::optional<item::ItemBuffEffect> timed_buff =
        MakeTimedBuffZoneEffect(*item, zone, field_id());
    if (item->spec_time() > 0 && !timed_buff) {
      continue;
    }
    buff_zone_targets_.clear();
    for (const user::User* user : user_pool_.users()) {
      if (!user->dead() &&
          IsInBuffZone(zone, user->position().x, user->position().y)) {
        buff_zone_targets_.push_back(user->character_id());
      }
    }
    for (const uint32_t character_id : buff_zone_targets_) {
      user::User* user = user_pool_.Find(character_id);
      if (user == nullptr || user->dead()) {
        continue;
      }
      if (timed_buff) {
        user->buffs().ApplyItemBuff(*timed_buff, zone.item_id, now);
        user->socket().SendPacket(
            net::packets::user::UserBuffzoneEffect(zone.item_id));
        continue;
      }
      if (item->spec_hp() >= 0) {
        std::ignore =
            user->item_use().ApplyStatChangeItemEffect(zone.item_id, now);
        continue;
      }
      const int32_t lost = std::min(-item->spec_hp(),
                                    user->character_data().character_stat().hp);
      if (lost <= 0) {
        continue;
      }
      user->socket().SendPacket(
          net::packets::user::UserEffectLocalIncDecHpEx(-lost));
      user_pool_.BroadcastCoalesced(
          net::packets::user::UserEffectRemoteIncDecHpEx(character_id, -lost),
          user);
      if (!zone.msg.empty()) {
        user->socket().SendPacket(net::packets::user::UserChatMsg(
            net::packets::user::ChatLogType::kSystem, zone.msg));
      }
      user->stat().IncHp(-lost);
    }
  }
}

}
