#include "game/skill/area_dot_request.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <vector>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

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

// MakeAffectedAreaLayer 0x4C4E0A adds 20 to the rect top before MakeLayer_Fog
constexpr int64_t kAreaFogTopInset = 20;
// MakeLayer_Fog 0x4BDB30 starts its first row 0.2 of the rect height down
constexpr int64_t kAreaFogRowStartDivisor = 5;
// A height after the inset that leaves MakeLayer_Fog room for one row only
constexpr int64_t kFootholdAreaFogHeight = 10;

// MakeLayer_Fog draws the one row of tiles with their origins on the floor
[[nodiscard]] PlacedAreaRect PlaceFootholdSegment(
    const field::AffectedAreaRect& segment, const field::AffectedAreaRect& box,
    const AreaDotRequestLimits& limits, field::AffectedAreaRect& placed) {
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
  const int64_t top = floor - kAreaFogTopInset -
                      kFootholdAreaFogHeight / kAreaFogRowStartDivisor;
  const int64_t bottom = top + kAreaFogTopInset + kFootholdAreaFogHeight;
  placed = field::AffectedAreaRect{.left = static_cast<int32_t>(left),
                                   .top = static_cast<int32_t>(top),
                                   .right = static_cast<int32_t>(right),
                                   .bottom = static_cast<int32_t>(bottom)};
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

void LogAreaDotRefused(const user::User& user, const int32_t skill_id,
                       const size_t rect_count, const std::string_view reason) {
  util::LogWarn("[Skill] {} area dot {} with {} rects refused: {}",
                user.character_id(), skill_id, rect_count, reason);
}

[[nodiscard]] std::span<const field::AffectedAreaRect> HeldRects(
    const HeldAreaDotRequests& held, const HeldAreaDotRequest& request) {
  return std::span(held.rects).subspan(request.first_rect, request.rect_count);
}

// Keeps the requests keep accepts in order and moves their rects down
template <typename Keep>
void KeepHeldAreaDots(HeldAreaDotRequests& held, const Keep& keep) {
  size_t kept_requests = 0;
  size_t kept_rects = 0;
  for (size_t index = 0; index < held.requests.size(); ++index) {
    HeldAreaDotRequest request = held.requests[index];
    if (!keep(request)) {
      continue;
    }
    if (request.first_rect != kept_rects) {
      std::ranges::copy(
          HeldRects(held, request),
          held.rects.begin() + static_cast<std::ptrdiff_t>(kept_rects));
    }
    request.first_rect = static_cast<uint32_t>(kept_rects);
    held.requests[kept_requests] = request;
    ++kept_requests;
    kept_rects += request.rect_count;
  }
  held.requests.resize(kept_requests);
  held.rects.resize(kept_rects);
}

void DropExpiredHeldAreaDots(const user::User& user, HeldAreaDotRequests& held,
                             const std::chrono::steady_clock::time_point now) {
  if (held.requests.empty() || now - held.requests.front().received <=
                                   constants::kAreaDotRequestWindow) {
    return;
  }
  KeepHeldAreaDots(held, [&](const HeldAreaDotRequest& request) {
    if (now - request.received <= constants::kAreaDotRequestWindow) {
      return true;
    }
    LogAreaDotRefused(user, request.skill_id, request.rect_count,
                      "no accepted attack followed it");
    return false;
  });
}

void PlaceAreaDotRects(user::User& user, field::Field& field,
                       const AreaDotRequestEntry& entry,
                       const stat::LearnedSkill& learned,
                       std::span<const field::AffectedAreaRect> rects,
                       const field::AffectedAreaRect& box,
                       const std::chrono::steady_clock::time_point now) {
  const int32_t skill_id = entry.skill_id;
  const wz::SkillLevelData data = learned.data();
  std::array<field::AffectedAreaRect, constants::kMaxAreaDotRects> placed{};
  size_t placed_count = 0;
  for (const field::AffectedAreaRect& rect :
       rects.first(std::min(rects.size(), placed.size()))) {
    const PlacedAreaRect result =
        entry.limits.rect_rule == AreaDotRectRule::kFootholdSegment
            ? PlaceFootholdSegment(rect, box, entry.limits,
                                   placed[placed_count])
            : PlaceCenterNearBox(rect, box, entry.limits, data,
                                 placed[placed_count]);
    if (result == PlacedAreaRect::kRefused) {
      LogAreaDotRefused(
          user, skill_id, rects.size(),
          "a rect larger than the level's lt / rb or away from its box");
      return;
    }
    if (result == PlacedAreaRect::kPlaced) {
      ++placed_count;
    }
  }
  if (placed_count == 0) {
    LogAreaDotRefused(user, skill_id, rects.size(),
                      "no rect crosses the attack's box");
    return;
  }
  uint32_t option = 0;
  if (entry.limits.option_skill_id != 0) {
    const stat::LearnedSkill option_skill =
        user.GetLearnedSkill(entry.limits.option_skill_id);
    option =
        option_skill.learned() ? static_cast<uint32_t>(option_skill.level) : 0;
  }
  field::AffectedAreaPool& pool = field.affected_area_pool();
  for (const field::AffectedAreaRect& rect :
       std::span(placed).first(placed_count)) {
    while (pool.CountOwned(user.character_id(), skill_id) >=
           entry.limits.max_own_areas) {
      const std::optional<field::ObjectId> oldest =
          pool.FindOldestOwned(user.character_id(), skill_id);
      if (!oldest) {
        break;
      }
      const field::AffectedArea* old_area = pool.Find(*oldest);
      if (old_area == nullptr || old_area->created >= now) {
        break;
      }
      pool.Remove(*oldest, false, field.user_pool());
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
    area.option = option;
    area.created = now;
    area.expires = now + std::chrono::seconds(data.time());
    if (pool.Create(area, field.user_pool()) == nullptr) {
      return;
    }
  }
  util::LogDebug("[Skill] {} area dot {} placed {} of {} rects, option {}",
                 user.character_id(), skill_id, placed_count, rects.size(),
                 option);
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

void PlaceHeldAreaDots(user::User& user, const int32_t area_skill_id,
                       const field::AffectedAreaRect& box,
                       const size_t requests,
                       const std::chrono::steady_clock::time_point now) {
  HeldAreaDotRequests& held = user.held_area_dots();
  DropExpiredHeldAreaDots(user, held, now);
  if (std::ranges::none_of(held.requests,
                           [area_skill_id](const HeldAreaDotRequest& request) {
                             return request.skill_id == area_skill_id;
                           })) {
    return;
  }
  const AreaDotRequestEntry* entry = FindAreaDotRequest(area_skill_id);
  field::Field* field = user.field();
  const stat::LearnedSkill learned = user.GetLearnedSkill(area_skill_id);
  const bool can_place =
      entry != nullptr && field != nullptr && !user.dead() && learned.learned();
  size_t placed_requests = 0;
  for (const HeldAreaDotRequest& request :
       held.requests | std::views::reverse) {
    if (request.skill_id != area_skill_id) {
      continue;
    }
    if (!can_place) {
      LogAreaDotRefused(user, area_skill_id, request.rect_count,
                        "not alive in a field with the skill learned");
      continue;
    }
    if (placed_requests >= requests) {
      LogAreaDotRefused(user, area_skill_id, request.rect_count,
                        "more CP 146s than its attack allows");
      continue;
    }
    ++placed_requests;
    PlaceAreaDotRects(user, *field, *entry, learned, HeldRects(held, request),
                      box, now);
  }
  KeepHeldAreaDots(held, [area_skill_id](const HeldAreaDotRequest& request) {
    return request.skill_id != area_skill_id;
  });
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
    const int32_t option_skill_id = table[i].limits.option_skill_id;
    if (option_skill_id != 0 &&
        wz::SkillInfo::Get().GetSkill(option_skill_id) == nullptr) {
      util::LogError("[Skill] area dot {} option skill {}, not in Skill.wz",
                     skill_id, option_skill_id);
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
    LogAreaDotRefused(user, request.skill_id, request.rect_count, reason);
  };
  if (user.field() == nullptr || user.dead()) {
    refuse("not alive in a field");
    return;
  }
  if (FindAreaDotRequest(request.skill_id) == nullptr) {
    refuse("no skill creates its area with CP 146");
    return;
  }
  if (!user.GetLearnedSkill(request.skill_id).learned()) {
    refuse("not learned");
    return;
  }
  if (request.rect_count == 0) {
    refuse("no rect");
    return;
  }
  HeldAreaDotRequests& held = user.held_area_dots();
  DropExpiredHeldAreaDots(user, held, now);
  if (held.requests.size() >= constants::kMaxHeldAreaDotRequests ||
      held.rects.size() + request.rect_count >
          constants::kMaxHeldAreaDotRects) {
    refuse("too many held before their attack");
    return;
  }
  if (held.requests.capacity() == 0) {
    held.requests.reserve(constants::kMaxHeldAreaDotRequests);
    held.rects.reserve(constants::kMaxHeldAreaDotRects);
  }
  held.requests.push_back(HeldAreaDotRequest{
      .skill_id = request.skill_id,
      .first_rect = static_cast<uint32_t>(held.rects.size()),
      .rect_count = static_cast<uint32_t>(request.rect_count),
      .received = now});
  const std::span<const field::AffectedAreaRect> rects = request.rect_list();
  held.rects.insert(held.rects.end(), rects.begin(), rects.end());
}

}  // namespace lonems::game::skill
