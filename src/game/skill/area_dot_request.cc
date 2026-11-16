#include "game/skill/area_dot_request.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/skill/skill_event.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// The area skill's SkillValues while a CP 146 may follow its attack
constexpr size_t kAreaDotTicketTimeValue = 0;
constexpr size_t kAreaDotTicketBoxValue = 1;
constexpr size_t kAreaDotTicketRequestsValue = 2;
constexpr uint32_t kTicketBoxFieldBits = 16;
constexpr size_t kTicketBoxFields = 4;

struct AreaDotRequestEntry {
  int32_t skill_id = 0;
  AreaDotRequestLimits limits;
};

std::vector<AreaDotRequestEntry>& AreaDotRequests() {
  static std::vector<AreaDotRequestEntry> requests;
  return requests;
}

const AreaDotRequestEntry* FindAreaDotRequest(const int32_t skill_id) {
  const std::vector<AreaDotRequestEntry>& table = AreaDotRequests();
  const auto found = std::ranges::lower_bound(table, skill_id, {},
                                              &AreaDotRequestEntry::skill_id);
  return found != table.end() && found->skill_id == skill_id ? &*found
                                                             : nullptr;
}

[[nodiscard]] int16_t ClampToTicketField(const int32_t value) {
  return static_cast<int16_t>(
      std::clamp<int32_t>(value, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
}

[[nodiscard]] int64_t PackTicketBox(const field::AffectedAreaRect& box) {
  const std::array<int16_t, kTicketBoxFields> fields = {
      ClampToTicketField(box.left), ClampToTicketField(box.top),
      ClampToTicketField(box.right), ClampToTicketField(box.bottom)};
  uint64_t bits = 0;
  for (size_t index = 0; index < fields.size(); ++index) {
    bits |= uint64_t{static_cast<uint16_t>(fields[index])}
            << (index * kTicketBoxFieldBits);
  }
  return std::bit_cast<int64_t>(bits);
}

[[nodiscard]] field::AffectedAreaRect UnpackTicketBox(const int64_t packed) {
  const auto bits = std::bit_cast<uint64_t>(packed);
  const auto coordinate = [bits](const size_t index) {
    return int32_t{static_cast<int16_t>(
        static_cast<uint16_t>(bits >> (index * kTicketBoxFieldBits)))};
  };
  return field::AffectedAreaRect{.left = coordinate(0),
                                 .top = coordinate(1),
                                 .right = coordinate(2),
                                 .bottom = coordinate(3)};
}

constexpr size_t kAreaDotRectBytes = 4 * sizeof(int32_t);

enum class PlacedAreaRect : uint8_t { kPlaced, kSkipped, kRefused };

[[nodiscard]] int64_t SegmentYAt(const int64_t x1, const int64_t y1,
                                 const int64_t x2, const int64_t y2,
                                 const int64_t x) {
  if (x1 == x2) {
    return std::max(y1, y2);
  }
  return y1 + (y2 - y1) * (x - x1) / (x2 - x1);
}

// The area keeps the level's lt / rb height with its bottom on the foothold
[[nodiscard]] PlacedAreaRect PlaceFootholdSegment(
    const field::AffectedAreaRect& segment, const field::AffectedAreaRect& box,
    const AreaDotRequestLimits& limits, const wz::SkillLevelData& data,
    field::AffectedAreaRect& placed) {
  const int64_t lo_x = std::min(segment.left, segment.right);
  const int64_t hi_x = std::max(segment.left, segment.right);
  if (hi_x < int64_t{box.left} - limits.side_slack ||
      lo_x > int64_t{box.right} + limits.side_slack) {
    return PlacedAreaRect::kRefused;
  }
  const int64_t left = std::max<int64_t>(lo_x, box.left);
  const int64_t right = std::min<int64_t>(hi_x, box.right);
  if (left >= right) {
    return PlacedAreaRect::kSkipped;
  }
  const int64_t floor =
      std::max(SegmentYAt(segment.left, segment.top, segment.right,
                          segment.bottom, left),
               SegmentYAt(segment.left, segment.top, segment.right,
                          segment.bottom, right));
  if (floor < int64_t{box.top} - limits.height_slack ||
      floor > int64_t{box.bottom} + limits.height_slack) {
    return PlacedAreaRect::kRefused;
  }
  const int64_t height = int64_t{data.rb_y()} - data.lt_y();
  if (height <= 0) {
    return PlacedAreaRect::kRefused;
  }
  placed = field::AffectedAreaRect{.left = static_cast<int32_t>(left),
                                   .top = static_cast<int32_t>(floor - height),
                                   .right = static_cast<int32_t>(right),
                                   .bottom = static_cast<int32_t>(floor)};
  return PlacedAreaRect::kPlaced;
}

[[nodiscard]] PlacedAreaRect PlaceCenterNearBox(
    const field::AffectedAreaRect& rect, const field::AffectedAreaRect& box,
    const AreaDotRequestLimits& limits, const wz::SkillLevelData& data,
    field::AffectedAreaRect& placed) {
  if (rect.left >= rect.right || rect.top >= rect.bottom ||
      int64_t{rect.right} - rect.left > data.rb_x() - data.lt_x() ||
      int64_t{rect.bottom} - rect.top > data.rb_y() - data.lt_y()) {
    return PlacedAreaRect::kRefused;
  }
  const int64_t side = limits.side_slack;
  const int64_t height = limits.height_slack;
  const int64_t center_x = (int64_t{rect.left} + rect.right) / 2;
  const int64_t center_y = (int64_t{rect.top} + rect.bottom) / 2;
  if (center_x < box.left - side || center_x > box.right + side ||
      center_y < box.top - height || center_y > box.bottom + height) {
    return PlacedAreaRect::kRefused;
  }
  placed = rect;
  return PlacedAreaRect::kPlaced;
}

}  // namespace

bool CreateAreaDotRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  delay = packet.Decode4();
  const uint16_t count = packet.Decode2();
  if (packet.failed()) {
    return false;
  }
  rect_count = std::min<size_t>(count, rects.size());
  for (field::AffectedAreaRect& rect : std::span(rects).first(rect_count)) {
    rect.left = static_cast<int32_t>(packet.Decode4());
    rect.top = static_cast<int32_t>(packet.Decode4());
    rect.right = static_cast<int32_t>(packet.Decode4());
    rect.bottom = static_cast<int32_t>(packet.Decode4());
  }
  const size_t dropped_bytes = (count - rect_count) * kAreaDotRectBytes;
  return !packet.failed() && packet.remaining() == dropped_bytes;
}

void IssueAreaDotTicket(user::User& user, const int32_t area_skill_id,
                        const field::AffectedAreaRect& box,
                        const int64_t requests,
                        const std::chrono::steady_clock::time_point now) {
  if (requests <= 0) {
    return;
  }
  std::ignore = user.SetSkillValue(area_skill_id, kAreaDotTicketTimeValue,
                                   util::SteadyMillis(now));
  std::ignore = user.SetSkillValue(area_skill_id, kAreaDotTicketBoxValue,
                                   PackTicketBox(box));
  std::ignore =
      user.SetSkillValue(area_skill_id, kAreaDotTicketRequestsValue, requests);
}

void RegisterAreaDotRequest(const int32_t skill_id,
                            const AreaDotRequestLimits limits) {
  AreaDotRequests().push_back({.skill_id = skill_id, .limits = limits});
}

bool FreezeAreaDotRequests() {
  std::vector<AreaDotRequestEntry>& table = AreaDotRequests();
  std::ranges::stable_sort(table, {}, &AreaDotRequestEntry::skill_id);
  bool valid = true;
  for (size_t i = 0; i < table.size(); ++i) {
    const int32_t skill_id = table[i].skill_id;
    if (i > 0 && table[i - 1].skill_id == skill_id) {
      util::LogError("[Skill] skill {} has two area dot requests", skill_id);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
      util::LogError("[Skill] area dot request for skill {}, not in Skill.wz",
                     skill_id);
      valid = false;
    }
  }
  table.shrink_to_fit();
  util::LogInfo("[Skill] {} area dot requests registered", table.size());
  return valid;
}

void OnUserCreateAreaDotRequest(
    user::User& user, const CreateAreaDotRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[Skill] {} area dot {} with {} rects refused: {}",
                  user.character_id(), request.skill_id, request.rect_count,
                  reason);
  };
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    refuse("not alive in a field");
    return;
  }
  const AreaDotRequestEntry* entry = FindAreaDotRequest(request.skill_id);
  if (entry == nullptr) {
    refuse("no skill creates its area with CP 146");
    return;
  }
  const int32_t skill_id = request.skill_id;
  const stat::LearnedSkill learned = user.GetLearnedSkill(skill_id);
  if (!learned.learned()) {
    refuse("not learned");
    return;
  }
  const SkillValues& values = user.skill_values();
  const int64_t attack_at = values.Get(skill_id, kAreaDotTicketTimeValue);
  const int64_t requests_left =
      values.Get(skill_id, kAreaDotTicketRequestsValue);
  if (attack_at == 0 || requests_left <= 0 ||
      util::SteadyMillis(now) - attack_at >
          constants::kAreaDotRequestWindow.count()) {
    refuse("no attack hit just before");
    return;
  }
  if (request.rect_count == 0) {
    refuse("no rect");
    return;
  }
  const wz::SkillLevelData data = learned.data();
  const field::AffectedAreaRect box =
      UnpackTicketBox(values.Get(skill_id, kAreaDotTicketBoxValue));
  std::array<field::AffectedAreaRect, constants::kMaxAreaDotRects> placed{};
  size_t placed_count = 0;
  for (const field::AffectedAreaRect& rect : request.rect_list()) {
    const PlacedAreaRect result =
        entry->limits.rect_rule == AreaDotRectRule::kFootholdSegment
            ? PlaceFootholdSegment(rect, box, entry->limits, data,
                                   placed[placed_count])
            : PlaceCenterNearBox(rect, box, entry->limits, data,
                                 placed[placed_count]);
    if (result == PlacedAreaRect::kRefused) {
      refuse("a rect larger than the level's lt / rb or away from its box");
      return;
    }
    if (result == PlacedAreaRect::kPlaced) {
      ++placed_count;
    }
  }
  if (placed_count == 0) {
    refuse("no rect crosses the attack's box");
    return;
  }
  if (requests_left > 1) {
    std::ignore = user.SetSkillValue(skill_id, kAreaDotTicketRequestsValue,
                                     requests_left - 1);
  } else {
    user.ClearSkillValues(skill_id);
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  for (const field::AffectedAreaRect& rect :
       std::span(placed).first(placed_count)) {
    while (pool.CountOwned(user.character_id(), skill_id) >=
           entry->limits.max_own_areas) {
      const std::optional<field::ObjectId> oldest =
          pool.FindOldestOwned(user.character_id(), skill_id);
      if (!oldest) {
        break;
      }
      const field::AffectedArea* old_area = pool.Find(*oldest);
      if (old_area == nullptr || old_area->created >= now) {
        break;
      }
      pool.Remove(*oldest, false, field->user_pool());
    }
    field::AffectedArea area;
    area.owner_id = user.character_id();
    area.skill_id = skill_id;
    area.level = static_cast<uint8_t>(
        std::clamp(learned.level, 0,
                   static_cast<int32_t>(std::numeric_limits<uint8_t>::max())));
    area.rect = rect;
    area.x = static_cast<int16_t>((int64_t{rect.left} + rect.right) / 2);
    area.y = static_cast<int16_t>((int64_t{rect.top} + rect.bottom) / 2);
    area.created = now;
    area.expires = now + std::chrono::seconds(data.time());
    if (pool.Create(area, field->user_pool()) == nullptr) {
      return;
    }
  }
}

}  // namespace lonems::game::skill
