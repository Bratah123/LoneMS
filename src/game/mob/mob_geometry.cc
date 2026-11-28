#include "game/mob/mob_geometry.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include "game/mob/mob.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {
namespace {

std::vector<std::unique_ptr<MobGeometry>>& GeometryTable() {
  static std::vector<std::unique_ptr<MobGeometry>> table;
  return table;
}

struct RegisteredMobBody {
  int32_t template_id = 0;
  MobRect body;
};

std::vector<RegisteredMobBody>& RegisteredMobBodyTable() {
  static std::vector<RegisteredMobBody> table;
  return table;
}

const MobRect* FindRegisteredMobBody(const int32_t template_id) {
  const auto& table = RegisteredMobBodyTable();
  if (table.empty() || template_id < table.front().template_id ||
      template_id > table.back().template_id) {
    return nullptr;
  }
  const auto found = std::ranges::lower_bound(table, template_id, {},
                                              &RegisteredMobBody::template_id);
  return found != table.end() && found->template_id == template_id
             ? &found->body
             : nullptr;
}

std::optional<MobRect> ReadRect(const wz::WzProperty node) {
  const auto lt = node["lt"];
  const auto rb = node["rb"];
  if (lt.type() != wz::WzNodeType::kVector ||
      rb.type() != wz::WzNodeType::kVector) {
    return std::nullopt;
  }
  const auto top_left = lt.GetVector();
  const auto bottom_right = rb.GetVector();
  if (top_left.x >= bottom_right.x || top_left.y >= bottom_right.y) {
    return std::nullopt;
  }
  return MobRect{.left = top_left.x,
                 .top = top_left.y,
                 .right = bottom_right.x,
                 .bottom = bottom_right.y};
}

wz::WzProperty MobFrameImage(const wz::MobTemplate& mob) {
  if (mob.link() != 0 && !mob.property()["stand"].valid()) {
    if (const auto* linked = wz::MobInfo::Get().GetMobTemplate(mob.link())) {
      return linked->property();
    }
  }
  return mob.property();
}

std::optional<MobRect> ReadBody(const wz::MobTemplate& mob) {
  const wz::WzProperty image = MobFrameImage(mob);
  auto rect = ReadRect(image["stand"]["0"].ResolveUol());
  if (!rect) {
    return std::nullopt;
  }
  for (const auto action : image) {
    const auto name = action.name();
    if (name != "stand" && !name.starts_with("hit") &&
        !name.starts_with("regen") && !name.starts_with("attack") &&
        !name.starts_with("skill")) {
      continue;
    }
    for (const auto frame : action.ResolveUol()) {
      const auto canvas = frame.ResolveUol();
      if (canvas.type() != wz::WzNodeType::kCanvas) {
        continue;
      }
      if (const auto frame_rect = ReadRect(canvas)) {
        rect->left = std::min(rect->left, frame_rect->left);
        rect->top = std::min(rect->top, frame_rect->top);
        rect->right = std::max(rect->right, frame_rect->right);
        rect->bottom = std::max(rect->bottom, frame_rect->bottom);
      }
    }
  }
  return rect;
}

bool ReadAttacks(const wz::MobTemplate& mob, MobGeometry& geometry) {
  bool has_area = false;
  for (size_t slot = 0; slot < mob.attacks().size(); ++slot) {
    const auto& attack = mob.attacks()[slot];
    const auto info = mob.property()[std::format("attack{}", attack.action)]
                          .ResolveUol()["info"]
                          .ResolveUol();
    const auto range = info["range"].ResolveUol();
    const auto rect = ReadRect(range);
    if (!rect) {
      util::LogError("[MobGeometry] {} attack slot {} has no rectangle",
                     mob.template_id(), slot);
      return false;
    }
    const MobAttackRange data{
        .rect = *rect,
        .start = range.GetInt("start", 0),
        .area_count = range.GetInt("areaCount", 0),
        .attack_count = range.GetInt("attackCount", 0),
        .attack_after = info.GetInt("attackAfter", -1),
        .rand_delay_attack = info.GetInt("randDelayAttack", 0),
        .only_fsm = info.GetInt("onlyFsm", 0) != 0};
    const auto shape = static_cast<MobAttackShape>(attack.type);
    if (data.attack_after < 0 ||
        (shape != MobAttackShape::kRectangle &&
         shape != MobAttackShape::kGround && shape != MobAttackShape::kArea) ||
        (shape == MobAttackShape::kArea &&
         (has_area || data.area_count <= 0 ||
          data.area_count > std::numeric_limits<uint32_t>::digits ||
          data.attack_count <= 0 || data.attack_count > data.area_count ||
          data.rand_delay_attack < 0 ||
          data.rand_delay_attack > std::numeric_limits<int16_t>::max()))) {
      util::LogError("[MobGeometry] {} attack slot {} has invalid geometry",
                     mob.template_id(), slot);
      return false;
    }
    has_area |= shape == MobAttackShape::kArea;
    geometry.attacks[slot] = data;
  }
  return true;
}

}  // namespace

bool LoadMobGeometry(const int32_t template_id) {
  if (FindMobGeometry(template_id) != nullptr) {
    return true;
  }
  const auto* mob = wz::MobInfo::Get().GetMobTemplate(template_id);
  if (mob == nullptr || mob->attacks().size() > kMaxMobGeometryAttacks) {
    util::LogError("[MobGeometry] {} is missing or has too many attacks",
                   template_id);
    return false;
  }
  auto geometry = std::make_unique<MobGeometry>();
  geometry->template_id = template_id;
  const auto body = ReadBody(*mob);
  if (!body) {
    util::LogError("[MobGeometry] {} has no body rectangle", template_id);
    return false;
  }
  geometry->body = *body;
  if (!ReadAttacks(*mob, *geometry)) {
    return false;
  }
  auto& table = GeometryTable();
  const auto at = std::ranges::lower_bound(
      table, template_id, {},
      [](const auto& entry) { return entry->template_id; });
  table.insert(at, std::move(geometry));
  return true;
}

const MobGeometry* FindMobGeometry(const int32_t template_id) {
  const auto& table = GeometryTable();
  if (table.empty() || template_id < table.front()->template_id ||
      template_id > table.back()->template_id) {
    return nullptr;
  }
  const auto found = std::ranges::lower_bound(
      table, template_id, {},
      [](const auto& entry) { return entry->template_id; });
  return found != table.end() && (*found)->template_id == template_id
             ? found->get()
             : nullptr;
}

bool LoadMobBody(const int32_t template_id) {
  if (FindMobGeometry(template_id) != nullptr ||
      FindRegisteredMobBody(template_id) != nullptr) {
    return true;
  }
  const auto* mob = wz::MobInfo::Get().GetMobTemplate(template_id);
  const std::optional<MobRect> body =
      mob != nullptr ? ReadBody(*mob) : std::nullopt;
  if (!body) {
    util::LogError("[MobGeometry] {} has no body rectangle", template_id);
    return false;
  }
  auto& table = RegisteredMobBodyTable();
  const auto at = std::ranges::lower_bound(table, template_id, {},
                                           &RegisteredMobBody::template_id);
  table.insert(at,
               RegisteredMobBody{.template_id = template_id, .body = *body});
  return true;
}

std::optional<MobRect> GetMobBody(const Mob& mob) {
  if (const MobGeometry* geometry = mob.geometry()) {
    return PlaceMobBody(mob, geometry->body);
  }
  if (const MobRect* body = FindRegisteredMobBody(mob.template_id())) {
    return PlaceMobBody(mob, *body);
  }
  return std::nullopt;
}

std::optional<MobRect> ReadMobTemplateBody(const wz::MobTemplate& mob) {
  return ReadBody(mob);
}

std::optional<MobRect> GetMobLocalBody(const Mob& mob) {
  if (const MobGeometry* geometry = mob.geometry()) {
    return geometry->body;
  }
  if (const MobRect* body = FindRegisteredMobBody(mob.template_id())) {
    return *body;
  }
  return ReadBody(mob.mob_template());
}

MobRect PlaceMobBody(const Mob& mob, const MobRect& local_body) {
  const wz::MobTemplate& data = mob.mob_template();
  const bool left =
      data.forced_flip() == 0 && (data.no_flip() != 0 || mob.facing_left());
  return MakeMobRect(local_body, mob.x(), mob.y(), left);
}

field::FieldPoint GetMobTargetPoint(const Mob& mob,
                                    const field::FieldPoint origin) {
  if (const auto body = GetMobBody(mob)) {
    return {.x = std::clamp(origin.x, body->left, body->right),
            .y = std::clamp(origin.y, body->top, body->bottom)};
  }
  return {.x = mob.x(), .y = mob.y()};
}

}  // namespace lonems::game::mob
