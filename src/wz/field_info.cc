#include "wz/field_info.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "util/ascii.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr uint8_t kFoothold = 0;
constexpr uint8_t kLadderRope = 1;
constexpr uint8_t kPortal = 2;
constexpr uint8_t kLife = 3;
constexpr uint8_t kReactor = 4;
constexpr uint8_t kArea = 5;
constexpr uint8_t kSeat = 6;
constexpr uint8_t kDirectionInfo = 7;
constexpr uint8_t kSectionCount = 8;

constexpr std::array<std::string_view, kSectionCount> kSectionNames{
    "foothold", "ladderRope", "portal", "life",
    "reactor",  "area",       "seat",   "directionInfo"};

struct SectionRange {
  size_t offset = 0;
  size_t count = 0;
  bool present = false;
};

using SectionRanges = std::array<SectionRange, kSectionCount>;

class SectionParser {
 public:
  SectionParser(int32_t field_id, std::vector<StaticFoothold>& footholds,
                std::vector<LadderOrRope>& ladder_ropes,
                std::vector<Portal>& portals, std::vector<FieldLife>& lives,
                std::vector<FieldReactor>& reactors,
                std::vector<AreaInfo>& areas, std::vector<FieldSeat>& seats,
                std::vector<DirectionNode>& direction_nodes)
      : field_id_(field_id),
        footholds_(footholds),
        ladder_ropes_(ladder_ropes),
        portals_(portals),
        lives_(lives),
        reactors_(reactors),
        areas_(areas),
        seats_(seats),
        direction_nodes_(direction_nodes) {}

  SectionRanges Parse(WzProperty image) {
    SectionRanges ranges;
    for (uint8_t section = 0; section < kSectionCount; ++section) {
      const WzProperty dir = image[kSectionNames[section]];
      if (!dir) {
        continue;
      }
      const size_t before = Size(section);
      ParseSection(section, dir);
      ranges[section] = {
          .offset = before, .count = Size(section) - before, .present = true};
    }
    const SectionRange& footholds = ranges[kFoothold];
    std::ranges::sort(
        std::span(footholds_).subspan(footholds.offset, footholds.count), {},
        &StaticFoothold::sn);
    const SectionRange& nodes = ranges[kDirectionInfo];
    std::ranges::sort(
        std::span(direction_nodes_).subspan(nodes.offset, nodes.count), {},
        &DirectionNode::index);
    return ranges;
  }

 private:
  [[nodiscard]] size_t Size(const uint8_t section) const {
    switch (section) {
      case kFoothold:
        return footholds_.size();
      case kLadderRope:
        return ladder_ropes_.size();
      case kPortal:
        return portals_.size();
      case kLife:
        return lives_.size();
      case kReactor:
        return reactors_.size();
      case kArea:
        return areas_.size();
      case kSeat:
        return seats_.size();
      default:
        return direction_nodes_.size();
    }
  }

  void ParseSection(const uint8_t section, WzProperty dir) {
    switch (section) {
      case kFoothold:
        ParseFootholds(dir);
        break;
      case kLadderRope:
        ParseLadderRopes(dir);
        break;
      case kPortal:
        ParsePortals(dir);
        break;
      case kLife:
        ParseLives(dir);
        break;
      case kReactor:
        ParseReactors(dir);
        break;
      case kArea:
        ParseAreas(dir);
        break;
      case kSeat:
        ParseSeats(dir);
        break;
      default:
        ParseDirectionNodes(dir);
        break;
    }
  }

  [[noreturn]] void Fail(const std::string_view what, WzProperty node) const {
    throw std::runtime_error(
        std::format("Map.wz field {}: {} at {}", field_id_, what, node.name()));
  }

  [[nodiscard]] int32_t RequireId(WzProperty node) const {
    const std::optional<int32_t> id = util::ParseInt32(node.name());
    if (!id) {
      Fail("non-numeric name", node);
    }
    return *id;
  }

  [[nodiscard]] int16_t ShortValue(WzProperty parent,
                                   const std::string_view key,
                                   WzProperty child) const {
    const int32_t value = child.GetInt(0);
    if (value < std::numeric_limits<int16_t>::min() ||
        value > std::numeric_limits<int16_t>::max()) {
      Fail(std::format("{}={} does not fit int16", key, value), parent);
    }
    return static_cast<int16_t>(value);
  }

  [[nodiscard]] int16_t ShortId(WzProperty node) const {
    const int32_t id = RequireId(node);
    if (id < 0 || id > std::numeric_limits<int16_t>::max()) {
      Fail("id does not fit int16", node);
    }
    return static_cast<int16_t>(id);
  }

  void ParseFootholds(WzProperty dir) {
    for (const WzProperty page : dir) {
      if (page.child_count() == 0) {
        continue;
      }
      const int16_t page_id = ShortId(page);
      for (const WzProperty zmass : page) {
        if (zmass.child_count() == 0) {
          continue;
        }
        const int16_t zmass_id = ShortId(zmass);
        for (const WzProperty foothold : zmass) {
          StaticFoothold entry;
          entry.sn = ShortId(foothold);
          entry.page = page_id;
          entry.zmass = zmass_id;
          uint16_t seen = 0;
          for (const WzProperty child : foothold) {
            const std::string_view key = child.name();
            if (key.empty()) {
              continue;
            }
            switch (key.front()) {
              case 'x':
                if (key == "x1" && (seen & (1U << 0)) == 0) {
                  seen |= 1U << 0;
                  entry.x1 = ShortValue(foothold, key, child);
                } else if (key == "x2" && (seen & (1U << 1)) == 0) {
                  seen |= 1U << 1;
                  entry.x2 = ShortValue(foothold, key, child);
                }
                break;
              case 'y':
                if (key == "y1" && (seen & (1U << 2)) == 0) {
                  seen |= 1U << 2;
                  entry.y1 = ShortValue(foothold, key, child);
                } else if (key == "y2" && (seen & (1U << 3)) == 0) {
                  seen |= 1U << 3;
                  entry.y2 = ShortValue(foothold, key, child);
                }
                break;
              case 'p':
                if (key == "prev" && (seen & (1U << 4)) == 0) {
                  seen |= 1U << 4;
                  entry.prev = ShortValue(foothold, key, child);
                } else if (key == "piece" && (seen & (1U << 5)) == 0) {
                  seen |= 1U << 5;
                  entry.piece = ShortValue(foothold, key, child);
                }
                break;
              case 'n':
                if (key == "next" && (seen & (1U << 6)) == 0) {
                  seen |= 1U << 6;
                  entry.next = ShortValue(foothold, key, child);
                }
                break;
              case 'f':
                if (key == "force" && (seen & (1U << 7)) == 0) {
                  seen |= 1U << 7;
                  entry.force = ShortValue(foothold, key, child);
                } else if (key == "forbidFallDown" && (seen & (1U << 8)) == 0) {
                  seen |= 1U << 8;
                  entry.forbid_fall_down = child.GetInt(0) != 0;
                }
                break;
              case 'd':
                if (key == "drag" && (seen & (1U << 9)) == 0) {
                  seen |= 1U << 9;
                  entry.drag = ShortValue(foothold, key, child);
                }
                break;
              case 'c':
                if (key == "cantThrough" && (seen & (1U << 10)) == 0) {
                  seen |= 1U << 10;
                  entry.cant_through = child.GetInt(0) != 0;
                }
                break;
              default:
                break;
            }
          }
          footholds_.push_back(entry);
        }
      }
    }
  }

  void ParseLadderRopes(WzProperty dir) {
    for (const WzProperty entry : dir) {
      LadderOrRope item;
      item.sn = RequireId(entry);
      uint16_t seen = 0;
      for (const WzProperty child : entry) {
        const std::string_view key = child.name();
        if (key == "x" && (seen & (1U << 0)) == 0) {
          seen |= 1U << 0;
          item.x = child.GetInt(0);
        } else if (key == "y1" && (seen & (1U << 1)) == 0) {
          seen |= 1U << 1;
          item.y1 = child.GetInt(0);
        } else if (key == "y2" && (seen & (1U << 2)) == 0) {
          seen |= 1U << 2;
          item.y2 = child.GetInt(0);
        } else if (key == "page" && (seen & (1U << 3)) == 0) {
          seen |= 1U << 3;
          item.page = child.GetInt(0);
        } else if (key == "piece" && (seen & (1U << 4)) == 0) {
          seen |= 1U << 4;
          item.piece = child.GetInt(0);
        } else if (key == "l" && (seen & (1U << 5)) == 0) {
          seen |= 1U << 5;
          item.ladder = child.GetInt(0) != 0;
        } else if (key == "uf" && (seen & (1U << 6)) == 0) {
          seen |= 1U << 6;
          item.upper_foothold = child.GetInt(0) != 0;
        } else if (key == "hideEU" && (seen & (1U << 7)) == 0) {
          seen |= 1U << 7;
          item.hide_eu = child.GetInt(0) != 0;
        } else if (key == "mouseOnlyEU" && (seen & (1U << 8)) == 0) {
          seen |= 1U << 8;
          item.mouse_only_eu = child.GetInt(0) != 0;
        }
      }
      ladder_ropes_.push_back(item);
    }
  }

  void ParsePortals(WzProperty dir) {
    struct PortalFieldAssign {
      std::string_view key;
      void (*apply)(Portal&, WzProperty);
    };
    static const auto kFields = [] {
      auto entries = std::to_array<PortalFieldAssign>({
          {.key = "pn",
           .apply = +[](Portal& p, WzProperty c) { p.name = c.GetString(); }},
          {.key = "pt",
           .apply = +[](Portal& p, WzProperty c) { p.type = c.GetInt(0); }},
          {.key = "x",
           .apply = +[](Portal& p, WzProperty c) { p.x = c.GetInt(0); }},
          {.key = "y",
           .apply = +[](Portal& p, WzProperty c) { p.y = c.GetInt(0); }},
          {.key = "tm",
           .apply =
               +[](Portal& p, WzProperty c) { p.target_field = c.GetInt(0); }},
          {.key = "tn",
           .apply =
               +[](Portal& p, WzProperty c) { p.target_name = c.GetString(); }},
          {.key = "script",
           .apply = +[](Portal& p, WzProperty c) { p.script = c.GetString(); }},
          {.key = "image",
           .apply = +[](Portal& p, WzProperty c) { p.image = c.GetString(); }},
          {.key = "reactorName",
           .apply = +[](Portal& p,
                        WzProperty c) { p.reactor_name = c.GetString(); }},
          {.key = "sessionValue",
           .apply = +[](Portal& p,
                        WzProperty c) { p.session_value = c.GetString(); }},
          {.key = "sessionValueKey",
           .apply = +[](Portal& p,
                        WzProperty c) { p.session_value_key = c.GetString(); }},
          {.key = "teamStartPoint",
           .apply = +[](Portal& p,
                        WzProperty c) { p.team_start_point = c.GetString(); }},
          {.key = "delay",
           .apply = +[](Portal& p, WzProperty c) { p.delay = c.GetInt(0); }},
          {.key = "horizontalImpact",
           .apply = +[](Portal& p,
                        WzProperty c) { p.horizontal_impact = c.GetInt(0); }},
          {.key = "verticalImpact",
           .apply = +[](Portal& p,
                        WzProperty c) { p.vertical_impact = c.GetInt(0); }},
          {.key = "hRange",
           .apply = +[](Portal& p, WzProperty c) { p.h_range = c.GetInt(0); }},
          {.key = "vRange",
           .apply = +[](Portal& p, WzProperty c) { p.v_range = c.GetInt(0); }},
          {.key = "hideTooltip",
           .apply = +[](Portal& p,
                        WzProperty c) { p.hide_tooltip = c.GetInt(0) != 0; }},
          {.key = "onlyOnce",
           .apply = +[](Portal& p,
                        WzProperty c) { p.only_once = c.GetInt(0) != 0; }},
          {.key = "enchantPortal",
           .apply = +[](Portal& p,
                        WzProperty c) { p.enchant_portal = c.GetInt(0) != 0; }},
          {.key = "shownAtMinimap",
           .apply =
               +[](Portal& p, WzProperty c) {
                 p.shown_at_minimap = c.GetInt(0) != 0;
               }},
          {.key = "teleport",
           .apply =
               +[](Portal& p, WzProperty c) { p.teleport = c.GetInt(0) != 0; }},
      });
      std::ranges::sort(entries, {}, &PortalFieldAssign::key);
      return entries;
    }();
    for (const WzProperty entry : dir) {
      Portal portal;
      portal.sn = RequireId(entry);
      uint32_t seen = 0;
      for (const WzProperty child : entry) {
        const PortalFieldAssign* found =
            util::FindSorted(kFields, child.name(), &PortalFieldAssign::key);
        if (found == nullptr) {
          continue;
        }
        const uint32_t bit = 1U
                             << static_cast<unsigned>(found - kFields.data());
        if ((seen & bit) == 0) {
          seen |= bit;
          found->apply(portal, child);
        }
      }
      portals_.push_back(portal);
    }
  }

  void AddLife(WzProperty entry) {
    struct LifeFieldAssign {
      std::string_view key;
      void (*apply)(FieldLife&, WzProperty);
    };
    static const auto kFields = [] {
      auto entries = std::to_array<LifeFieldAssign>({
          {.key = "id",
           .apply = +[](FieldLife& l, WzProperty c) { l.id = c.GetInt(0); }},
          {.key = "x",
           .apply = +[](FieldLife& l, WzProperty c) { l.x = c.GetInt(0); }},
          {.key = "y",
           .apply = +[](FieldLife& l, WzProperty c) { l.y = c.GetInt(0); }},
          {.key = "cy",
           .apply = +[](FieldLife& l, WzProperty c) { l.cy = c.GetInt(0); }},
          {.key = "fh",
           .apply = +[](FieldLife& l, WzProperty c) { l.fh = c.GetInt(0); }},
          {.key = "rx0",
           .apply = +[](FieldLife& l, WzProperty c) { l.rx0 = c.GetInt(0); }},
          {.key = "rx1",
           .apply = +[](FieldLife& l, WzProperty c) { l.rx1 = c.GetInt(0); }},
          {.key = "mobTime",
           .apply =
               +[](FieldLife& l, WzProperty c) { l.mob_time = c.GetInt(0); }},
          {.key = "mobAliveReq",
           .apply = +[](FieldLife& l,
                        WzProperty c) { l.mob_alive_req = c.GetInt(0); }},
          {.key = "regenStart",
           .apply = +[](FieldLife& l,
                        WzProperty c) { l.regen_start = c.GetInt(0); }},
          {.key = "limitedname",
           .apply = +[](FieldLife& l,
                        WzProperty c) { l.limited_name = c.GetString(); }},
          {.key = "f",
           .apply =
               +[](FieldLife& l, WzProperty c) { l.flip = c.GetInt(0) != 0; }},
          {.key = "hide",
           .apply =
               +[](FieldLife& l, WzProperty c) { l.hide = c.GetInt(0) != 0; }},
          {.key = "mobTimeOnDie",
           .apply =
               +[](FieldLife& l, WzProperty c) {
                 l.mob_time_on_die = c.GetInt(0) != 0;
               }},
          {.key = "useDay",
           .apply = +[](FieldLife& l,
                        WzProperty c) { l.use_day = c.GetInt(0) != 0; }},
          {.key = "useNight",
           .apply = +[](FieldLife& l,
                        WzProperty c) { l.use_night = c.GetInt(0) != 0; }},
          {.key = "dummy",
           .apply =
               +[](FieldLife& l, WzProperty c) { l.dummy = c.GetInt(0) != 0; }},
      });
      std::ranges::sort(entries, {}, &LifeFieldAssign::key);
      return entries;
    }();
    FieldLife life;
    std::string_view type;
    bool seen_type = false;
    uint32_t seen = 0;
    for (const WzProperty child : entry) {
      const std::string_view key = child.name();
      if (key == "type") {
        if (!seen_type) {
          seen_type = true;
          type = child.GetString();
        }
        continue;
      }
      const LifeFieldAssign* found =
          util::FindSorted(kFields, key, &LifeFieldAssign::key);
      if (found == nullptr) {
        continue;
      }
      const uint32_t bit = 1U << static_cast<unsigned>(found - kFields.data());
      if ((seen & bit) == 0) {
        seen |= bit;
        found->apply(life, child);
      }
    }
    if (type != "m" && type != "n") {
      Fail(std::format("life type \"{}\"", type), entry);
    }
    life.type = type == "m" ? LifeType::kMob : LifeType::kNpc;
    lives_.push_back(life);
  }

  // life/isCategory=1 maps group their spawns one level deeper
  void ParseLives(WzProperty dir) {
    for (const WzProperty entry : dir) {
      if (entry.type() != WzNodeType::kDirectory) {
        continue;
      }
      if (entry["type"]) {
        AddLife(entry);
        continue;
      }
      for (const WzProperty nested : entry) {
        if (nested.type() == WzNodeType::kDirectory) {
          AddLife(nested);
        }
      }
    }
  }

  void ParseReactors(WzProperty dir) {
    for (const WzProperty entry : dir) {
      reactors_.push_back({
          .id = entry.GetInt("id", 0),
          .x = entry.GetInt("x", 0),
          .y = entry.GetInt("y", 0),
          .reactor_time = entry.GetInt("reactorTime", 0),
          .name = entry["name"].GetString(),
          .flip = entry.GetInt("f", 0) != 0,
          .phantom_forest = entry.GetInt("phantomForest", 0) != 0,
      });
    }
  }

  void ParseAreas(WzProperty dir) {
    for (const WzProperty entry : dir) {
      areas_.push_back({
          .name = entry.name(),
          .x1 = entry.GetInt("x1", 0),
          .y1 = entry.GetInt("y1", 0),
          .x2 = entry.GetInt("x2", 0),
          .y2 = entry.GetInt("y2", 0),
          .team = entry["team"].GetString(),
      });
    }
  }

  void ParseSeats(WzProperty dir) {
    for (const WzProperty entry : dir) {
      const std::optional<int32_t> sn = util::ParseInt32(entry.name());
      if (sn && entry.type() == WzNodeType::kVector) {
        seats_.push_back({.sn = *sn, .position = entry.GetVector()});
      }
    }
  }

  void ParseDirectionNodes(WzProperty dir) {
    for (const WzProperty entry : dir) {
      const std::optional<int32_t> index = util::ParseInt32(entry.name());
      if (!index || *index < 0 ||
          std::cmp_greater_equal(*index, kMaxDirectionNodes)) {
        Fail("directionInfo node index out of range", entry);
      }
      DirectionNode node{.index = static_cast<uint8_t>(*index),
                         .x = entry.GetInt("x", 0),
                         .y = entry.GetInt("y", 0),
                         .forced_input = entry.GetInt("forcedInput", 0)};
      for (const WzProperty event : entry["EventQ"]) {
        if (node.event_count == kMaxDirectionNodeEvents) {
          Fail("directionInfo EventQ has too many entries", entry);
        }
        node.event_q[node.event_count++] = event.GetString();
      }
      direction_nodes_.push_back(node);
    }
  }

  int32_t field_id_;
  std::vector<StaticFoothold>& footholds_;
  std::vector<LadderOrRope>& ladder_ropes_;
  std::vector<Portal>& portals_;
  std::vector<FieldLife>& lives_;
  std::vector<FieldReactor>& reactors_;
  std::vector<AreaInfo>& areas_;
  std::vector<FieldSeat>& seats_;
  std::vector<DirectionNode>& direction_nodes_;
};

template <typename T>
std::span<const T> SliceSection(const std::vector<T>& values,
                                const SectionRange& range) {
  return std::span(values).subspan(range.offset, range.count);
}

constexpr auto kTaggedObjectLayerNames =
    std::to_array<std::string_view>({"0", "1", "2", "3", "4", "5", "6", "7"});

SectionRange ParseFieldTaggedObjects(const int32_t field_id, WzProperty image,
                                     std::vector<TaggedObject>& tagged) {
  SectionRange range{.offset = tagged.size(), .count = 0, .present = false};
  for (const std::string_view layer_name : kTaggedObjectLayerNames) {
    const WzProperty layer = image[layer_name];
    if (!layer) {
      continue;
    }
    range.present = true;
    for (const WzProperty object : layer["obj"]) {
      // 910001000 has "production_92040000 " with a trailing space
      const std::string_view tag = util::TrimAscii(object["tags"].GetString());
      if (tag.empty()) {
        continue;
      }
      if (tagged.size() - range.offset == kMaxFieldTemplateTaggedObjects) {
        util::LogDebug(
            "[Wz] Map.wz field {}: more than {} tagged objects, the rest are "
            "ignored",
            field_id, kMaxFieldTemplateTaggedObjects);
        range.count = tagged.size() - range.offset;
        return range;
      }
      tagged.push_back(
          {.tag = tag, .x = object.GetInt("x", 0), .y = object.GetInt("y", 0)});
    }
  }
  range.count = tagged.size() - range.offset;
  return range;
}

SectionRange ParseBuffZones(const int32_t field_id, WzProperty dir,
                            std::vector<BuffZoneInfo>& zones) {
  SectionRange range{
      .offset = zones.size(), .count = 0, .present = static_cast<bool>(dir)};
  for (const WzProperty zone : dir) {
    if (zones.size() - range.offset == kMaxBuffZones) {
      util::LogWarn("[Wz] Map.wz field {}: BuffZone has over {} zones",
                    field_id, kMaxBuffZones);
      break;
    }
    zones.push_back({.name = zone.name(),
                     .x1 = zone.GetInt("x1", 0),
                     .y1 = zone.GetInt("y1", 0),
                     .x2 = zone.GetInt("x2", 0),
                     .y2 = zone.GetInt("y2", 0),
                     .item_id = zone.GetInt("ItemID", 0),
                     .interval_seconds = zone.GetInt("Interval", 0),
                     .duration = zone.GetInt("Duration", 0),
                     .msg = zone["msg"].GetString()});
  }
  range.count = zones.size() - range.offset;
  return range;
}

// An Obj.wz node a layer obj names by oS / l0 / l1 / l2
struct ObstacleNode {
  std::string_view image;
  std::string_view l0;
  std::string_view l1;
  std::string_view l2;
  ObstacleInfo info;

  [[nodiscard]] auto key() const { return std::tie(image, l0, l1, l2); }
};

constexpr std::string_view kImageSuffix = ".img";

// Every Map.wz/Obj node with obstacle and a disease, sorted by its path
std::vector<ObstacleNode> IndexDiseaseObstacles(WzProperty obj_dir) {
  std::vector<ObstacleNode> index;
  for (const WzProperty image : obj_dir) {
    std::string_view image_name = image.name();
    if (!image_name.ends_with(kImageSuffix)) {
      continue;
    }
    image_name.remove_suffix(kImageSuffix.size());
    for (const WzProperty l0 : image) {
      for (const WzProperty l1 : l0) {
        for (const WzProperty l2 : l1) {
          const int32_t disease = l2.GetInt("disease", 0);
          if (l2.GetInt("obstacle", 0) == 0 || disease == 0) {
            continue;
          }
          index.push_back({.image = image_name,
                           .l0 = l0.name(),
                           .l1 = l1.name(),
                           .l2 = l2.name(),
                           .info = {.damage = l2.GetInt("damage", 0),
                                    .disease = disease,
                                    .level = l2.GetInt("level", 0)}});
        }
      }
    }
  }
  std::ranges::sort(index, {}, &ObstacleNode::key);
  return index;
}

SectionRange ParseFieldObstacles(const int32_t field_id, WzProperty image,
                                 std::span<const ObstacleNode> index,
                                 std::vector<ObstacleInfo>& obstacles) {
  SectionRange range{.offset = obstacles.size(), .count = 0, .present = false};
  for (const std::string_view layer_name : kTaggedObjectLayerNames) {
    const WzProperty layer = image[layer_name];
    if (!layer) {
      continue;
    }
    range.present = true;
    if (index.empty()) {
      continue;
    }
    for (const WzProperty object : layer["obj"]) {
      const auto key =
          std::make_tuple(object["oS"].GetString(), object["l0"].GetString(),
                          object["l1"].GetString(), object["l2"].GetString());
      const auto found =
          std::ranges::lower_bound(index, key, {}, &ObstacleNode::key);
      if (found == index.end() || found->key() != key) {
        continue;
      }
      const ObstacleInfo& info = found->info;
      const std::span<const ObstacleInfo> placed =
          std::span(obstacles).subspan(range.offset);
      if (std::ranges::any_of(placed, [&info](const ObstacleInfo& other) {
            return other.damage == info.damage &&
                   other.disease == info.disease && other.level == info.level;
          })) {
        continue;
      }
      if (placed.size() == kMaxFieldObstacles) {
        util::LogWarn(
            "[Wz] Map.wz field {}: over {} disease obstacles, the rest are "
            "ignored",
            field_id, kMaxFieldObstacles);
        range.count = obstacles.size() - range.offset;
        return range;
      }
      obstacles.push_back(info);
    }
  }
  range.count = obstacles.size() - range.offset;
  return range;
}

struct FieldHazardRanges {
  SectionRange buff_zones;
  SectionRange obstacles;
  SectionRange field_attack_obj_spawns;
};

SectionRange ParseFieldAttackObjSpawns(
    const int32_t field_id, WzProperty dir,
    std::vector<FieldAttackObjSpawn>& spawns) {
  SectionRange range{
      .offset = spawns.size(), .count = 0, .present = static_cast<bool>(dir)};
  for (const WzProperty row : dir) {
    if (spawns.size() - range.offset == kMaxFieldAttackObjSpawns) {
      util::LogWarn("[Wz] Map.wz field {}: fieldAttackObj has over {} rows",
                    field_id, kMaxFieldAttackObjSpawns);
      break;
    }
    const std::string_view tag =
        util::TrimAscii(row["regenObjTag"].GetString());
    const int32_t template_id = row.GetInt("id", 0);
    if (tag.empty() || template_id <= 0) {
      continue;
    }
    spawns.push_back({.template_id = template_id,
                      .tag = tag,
                      .regen_time = row.GetInt("regenTime", 0),
                      .destroy_time = row.GetInt("destroyTime", 0),
                      .flip = row.GetInt("flip", 0) != 0});
  }
  range.count = spawns.size() - range.offset;
  return range;
}

[[nodiscard]] bool TagListHas(std::string_view tags,
                              const std::string_view tag) {
  while (!tags.empty()) {
    const size_t comma = tags.find(',');
    if (util::TrimAscii(tags.substr(0, comma)) == tag) {
      return true;
    }
    if (comma == std::string_view::npos) {
      break;
    }
    tags.remove_prefix(comma + 1);
  }
  return false;
}

void ResolveFieldAttackObjSpawns(const FieldTemplate& field,
                                 const std::span<FieldAttackObjSpawn> spawns) {
  for (FieldAttackObjSpawn& spawn : spawns) {
    const auto anchor = std::ranges::find_if(
        field.tagged_objects(),
        [&](const auto& object) { return TagListHas(object.tag, spawn.tag); });
    if (anchor == field.tagged_objects().end()) {
      util::LogWarn(
          "[Wz] Map.wz field {}: fieldAttackObj tag '{}' marks no "
          "object",
          field.field_id(), spawn.tag);
      continue;
    }
    spawn.x = anchor->x;
    spawn.y = anchor->y;
    spawn.anchored = true;
  }
}

struct EscortNodeRange {
  SectionRange range;
  int32_t start = 0;
  int32_t end = 0;
};

bool ParseEscortNode(const int32_t field_id, WzProperty entry,
                     EscortNode& node) {
  node.key = entry.GetInt("key", 0);
  node.x = entry.GetInt("x", 0);
  node.y = entry.GetInt("y", 0);
  const int32_t attr = entry.GetInt("attr", 0);
  if (attr < std::to_underlying(EscortNodeAttr::kWalk) ||
      attr > std::to_underlying(EscortNodeAttr::kStop)) {
    util::LogWarn("[Wz] Map.wz field {}: nodeInfo node {} has attr {}",
                  field_id, node.key, attr);
    return false;
  }
  node.attr = static_cast<EscortNodeAttr>(attr);
  for (const WzProperty edge : entry["edge"]) {
    if (node.edge_count == kMaxEscortNodeEdges) {
      util::LogWarn("[Wz] Map.wz field {}: nodeInfo node {} has over {} edges",
                    field_id, node.key, kMaxEscortNodeEdges);
      return false;
    }
    node.edge[node.edge_count++] = edge.GetInt();
  }
  const WzProperty stop = entry["stopInfo"];
  if (!stop) {
    return true;
  }
  node.has_stop = true;
  node.stop.stop_duration = stop.GetInt("stopDuration", 0);
  node.stop.say_tic = stop.GetInt("sayTic", 0);
  node.stop.chat_balloon = stop.GetInt("chatBalloon", 0);
  node.stop.is_weather = stop.GetInt("isWeather", 0) != 0;
  node.stop.is_repeat = stop.GetInt("isRepeat", 0) != 0;
  node.stop.is_random = stop.GetInt("isRandom", 0) != 0;
  for (const WzProperty line : stop["sayInfo"]) {
    if (line.type() != WzNodeType::kDirectory) {
      continue;
    }
    if (node.stop.say_count == kMaxEscortSayLines) {
      util::LogWarn("[Wz] Map.wz field {}: nodeInfo node {} has over {} lines",
                    field_id, node.key, kMaxEscortSayLines);
      break;
    }
    node.stop.say_info[node.stop.say_count++] = {
        .say = line["say"].GetString(), .act = line["act"].GetString()};
  }
  return true;
}

EscortNodeRange ParseFieldEscortNodes(const int32_t field_id, WzProperty image,
                                      std::vector<EscortNode>& nodes) {
  EscortNodeRange parsed{
      .range = {.offset = nodes.size(), .count = 0, .present = false}};
  const WzProperty info = image["nodeInfo"];
  if (!info) {
    return parsed;
  }
  parsed.range.present = true;
  parsed.start = info.GetInt("start", 0);
  parsed.end = info.GetInt("end", 0);
  for (const WzProperty entry : info) {
    if (entry.type() != WzNodeType::kDirectory || entry.name() == "edgeInfo") {
      continue;
    }
    if (nodes.size() - parsed.range.offset == kMaxEscortNodes) {
      util::LogWarn("[Wz] Map.wz field {}: nodeInfo has over {} nodes",
                    field_id, kMaxEscortNodes);
      break;
    }
    EscortNode node;
    if (ParseEscortNode(field_id, entry, node)) {
      nodes.push_back(node);
    }
  }
  const std::span<EscortNode> own =
      std::span(nodes).subspan(parsed.range.offset);
  std::ranges::sort(own, {}, &EscortNode::key);
  if (std::ranges::adjacent_find(own, {}, &EscortNode::key) != own.end()) {
    util::LogWarn("[Wz] Map.wz field {}: nodeInfo repeats a node key",
                  field_id);
    nodes.resize(parsed.range.offset);
  }
  parsed.range.count = nodes.size() - parsed.range.offset;
  return parsed;
}

struct FieldStageSectionRanges {
  SectionRange regens;
  SectionRange mob_teleport_points;
  SectionRange no_skill_classes;
  SectionRange no_skill_skills;
  SectionRange only_use_skill_classes;
  SectionRange only_use_skill_skills;
  SectionRange permitted_skills;
};

SectionRange ParseTaggedObjectRegens(const int32_t field_id, WzProperty dir,
                                     std::vector<TaggedObjectRegen>& regens) {
  SectionRange range{
      .offset = regens.size(), .count = 0, .present = static_cast<bool>(dir)};
  for (const WzProperty entry : dir) {
    if (regens.size() - range.offset == kMaxTaggedObjectRegens) {
      util::LogWarn("[Wz] Map.wz field {}: taggedObjRegenInfo has over {} rows",
                    field_id, kMaxTaggedObjectRegens);
      break;
    }
    const std::string_view tag = entry["sTag"].GetString();
    if (!tag.empty()) {
      regens.push_back({.tag = tag,
                        .remove_time = entry.GetInt("removeTime", 0),
                        .regen_time = entry.GetInt("regenTime", 0),
                        .foot_hold_off_y = entry.GetInt("footHoldOffY", 0)});
    }
  }
  range.count = regens.size() - range.offset;
  return range;
}

SectionRange ParseMobTeleportPoints(const int32_t field_id, WzProperty dir,
                                    std::vector<MobTeleportPoint>& points) {
  SectionRange range{
      .offset = points.size(), .count = 0, .present = static_cast<bool>(dir)};
  for (const WzProperty entry : dir) {
    if (points.size() - range.offset == kMaxMobTeleportPoints) {
      util::LogWarn("[Wz] Map.wz field {}: mobTeleport has over {} points",
                    field_id, kMaxMobTeleportPoints);
      break;
    }
    points.push_back({.x = entry.GetInt("x", 0), .y = entry.GetInt("y", 0)});
  }
  range.count = points.size() - range.offset;
  return range;
}

SectionRange ParseNoSkillValues(const int32_t field_id, WzProperty dir,
                                std::vector<int32_t>& values) {
  SectionRange range{
      .offset = values.size(), .count = 0, .present = static_cast<bool>(dir)};
  for (const WzProperty entry : dir) {
    if (values.size() - range.offset == kMaxNoSkillEntries) {
      util::LogWarn("[Wz] Map.wz field {}: noSkill/{} has over {} entries",
                    field_id, dir.name(), kMaxNoSkillEntries);
      break;
    }
    values.push_back(entry.GetInt());
  }
  range.count = values.size() - range.offset;
  return range;
}

FieldStageSectionRanges ParseFieldStageSections(
    const int32_t field_id, WzProperty image,
    std::vector<TaggedObjectRegen>& regens,
    std::vector<MobTeleportPoint>& points, std::vector<int32_t>& no_skill) {
  const WzProperty no_skill_dir = image["noSkill"];
  const WzProperty only_use_skill_dir = image["onlyUseSkill"];
  FieldStageSectionRanges ranges{
      .regens = ParseTaggedObjectRegens(
          field_id, image["info"]["taggedObjRegenInfo"], regens),
      .mob_teleport_points =
          ParseMobTeleportPoints(field_id, image["mobTeleport"], points),
      .no_skill_classes =
          ParseNoSkillValues(field_id, no_skill_dir["class"], no_skill),
      .no_skill_skills =
          ParseNoSkillValues(field_id, no_skill_dir["skill"], no_skill),
      .only_use_skill_classes =
          ParseNoSkillValues(field_id, only_use_skill_dir["class"], no_skill),
      .only_use_skill_skills =
          ParseNoSkillValues(field_id, only_use_skill_dir["skill"], no_skill),
      .permitted_skills =
          ParseNoSkillValues(field_id, image["permittedSkill"], no_skill)};
  ranges.no_skill_classes.present = static_cast<bool>(no_skill_dir);
  ranges.no_skill_skills.present = ranges.no_skill_classes.present;
  ranges.only_use_skill_classes.present = static_cast<bool>(only_use_skill_dir);
  ranges.only_use_skill_skills.present = ranges.only_use_skill_classes.present;
  return ranges;
}

// The cloud sprites' footholds sit within this of the object's x
constexpr int32_t kTaggedObjectFootholdReach = 100;

[[nodiscard]] std::optional<double> FootholdYAt(const StaticFoothold& foothold,
                                                const int32_t x) {
  if (foothold.x1 == foothold.x2 || x < std::min(foothold.x1, foothold.x2) ||
      x > std::max(foothold.x1, foothold.x2)) {
    return std::nullopt;
  }
  return foothold.y1 + (static_cast<double>(foothold.y2 - foothold.y1) *
                        (x - foothold.x1) / (foothold.x2 - foothold.x1));
}

[[nodiscard]] double FootholdDistance(const StaticFoothold& foothold,
                                      const int32_t x, const int32_t y) {
  if (const std::optional<double> at = FootholdYAt(foothold, x)) {
    return std::abs(*at - y);
  }
  const int32_t dx =
      std::min(std::abs(x - foothold.x1), std::abs(x - foothold.x2));
  const int32_t dy =
      std::min(std::abs(y - foothold.y1), std::abs(y - foothold.y2));
  return dx + dy;
}

// The first foothold under (x, y), else the nearest one
[[nodiscard]] const StaticFoothold* FindTaggedObjectFoothold(
    const std::span<const StaticFoothold> footholds, const int32_t x,
    const int32_t y) {
  const StaticFoothold* under = nullptr;
  double under_y = 0;
  const StaticFoothold* nearest = nullptr;
  double nearest_distance = 0;
  for (const StaticFoothold& foothold : footholds) {
    if (const std::optional<double> at = FootholdYAt(foothold, x);
        at && *at >= y && (under == nullptr || *at < under_y)) {
      under = &foothold;
      under_y = *at;
    }
    const double distance = FootholdDistance(foothold, x, y);
    if (nearest == nullptr || distance < nearest_distance) {
      nearest = &foothold;
      nearest_distance = distance;
    }
  }
  return under != nullptr ? under : nearest;
}

void AddTaggedObjectFoothold(TaggedObjectRegen& regen, const int16_t sn) {
  if (std::ranges::contains(regen.footholds(), sn) ||
      regen.foothold_count == kMaxTaggedObjectRegenFootholds) {
    return;
  }
  regen.foothold[regen.foothold_count++] = sn;
}

// From under (x, y + footHoldOffY), the chain while it reaches the object
void ResolveTaggedObjectRegenFootholds(
    const int32_t field_id, const FieldTemplate& field,
    const std::span<TaggedObjectRegen> regens) {
  for (TaggedObjectRegen& regen : regens) {
    for (const TaggedObject& object : field.tagged_objects()) {
      if (object.tag != regen.tag) {
        continue;
      }
      const StaticFoothold* start = FindTaggedObjectFoothold(
          field.footholds(), object.x, object.y + regen.foot_hold_off_y);
      if (start == nullptr) {
        continue;
      }
      AddTaggedObjectFoothold(regen, start->sn);
      const auto reaches = [&](const StaticFoothold& foothold) {
        return std::max(foothold.x1, foothold.x2) >=
                   object.x - kTaggedObjectFootholdReach &&
               std::min(foothold.x1, foothold.x2) <=
                   object.x + kTaggedObjectFootholdReach;
      };
      for (const bool forward : {false, true}) {
        const StaticFoothold* current = start;
        for (size_t step = 0; step < kMaxTaggedObjectRegenFootholds; ++step) {
          const StaticFoothold* link =
              field.GetFoothold(forward ? current->next : current->prev);
          if (link == nullptr || link == start || !reaches(*link)) {
            break;
          }
          AddTaggedObjectFoothold(regen, link->sn);
          current = link;
        }
      }
    }
    if (regen.foothold_count == 0) {
      util::LogDebug("[Wz] Map.wz field {}: regen tag {} has no foothold",
                     field_id, regen.tag);
    }
  }
}

}  // namespace

void FieldInfo::LoadInfo(FieldTemplate& field, WzProperty info) {
  struct FieldInfoAssign {
    std::string_view key;
    void (*apply)(FieldTemplate&, WzProperty);
  };
  static const auto kFields = [] {
    auto entries = std::to_array<FieldInfoAssign>({
#define LONEMS_FIELD_INFO_LOAD_INT(accessor, key) \
  {key, +[](FieldTemplate& f, WzProperty p) { f.accessor##_ = p.GetInt(0); }},
        LONEMS_FIELD_INFO_INTS(LONEMS_FIELD_INFO_LOAD_INT)
#undef LONEMS_FIELD_INFO_LOAD_INT
#define LONEMS_FIELD_INFO_LOAD_DOUBLE(accessor, key) \
  {key,                                              \
   +[](FieldTemplate& f, WzProperty p) { f.accessor##_ = p.GetDouble(0); }},
            LONEMS_FIELD_INFO_DOUBLES(LONEMS_FIELD_INFO_LOAD_DOUBLE)
#undef LONEMS_FIELD_INFO_LOAD_DOUBLE
#define LONEMS_FIELD_INFO_LOAD_STRING(accessor, key) \
  {key, +[](FieldTemplate& f, WzProperty p) { f.accessor##_ = p.GetString(); }},
                LONEMS_FIELD_INFO_STRINGS(LONEMS_FIELD_INFO_LOAD_STRING)
#undef LONEMS_FIELD_INFO_LOAD_STRING
    });
    std::ranges::stable_sort(entries, {}, &FieldInfoAssign::key);
    return entries;
  }();
  std::bitset<kFields.size()> seen;
  for (const WzProperty child : info) {
    const auto [first, last] = std::ranges::equal_range(
        kFields, child.name(), {}, &FieldInfoAssign::key);
    for (const auto* it = first; it != last; ++it) {
      const auto slot = static_cast<size_t>(it - kFields.begin());
      if (!seen.test(slot)) {
        seen.set(slot);
        it->apply(field, child);
      }
    }
  }
}

const StaticFoothold* FieldTemplate::GetFoothold(const int32_t sn) const {
  return util::FindSorted(footholds_, sn, &StaticFoothold::sn);
}

const DirectionNode* FieldTemplate::GetDirectionNode(
    const int32_t index) const {
  const auto found = std::ranges::lower_bound(direction_nodes_, index, {},
                                              &DirectionNode::index);
  return found != direction_nodes_.end() && std::cmp_equal(found->index, index)
             ? &*found
             : nullptr;
}

bool FieldTemplate::IsSkillPermitted(const int32_t skill_id) const {
  return std::ranges::contains(permitted_skills_, skill_id);
}

const EscortNode* EscortNodeInfo::GetNode(const int32_t key) const {
  return util::FindSorted(nodes, key, &EscortNode::key);
}

const Portal* FieldTemplate::GetPortalByName(
    const std::string_view name) const {
  return util::FindPtr(portals_, name, &Portal::name);
}

WzProperty FieldTemplate::section_property(
    const std::string_view section) const {
  if (property_[section] || !link_property_) {
    return property_;
  }
  return link_property_;
}

FieldInfo FieldInfo::Load(const WzPackage& map_wz) {
  FieldInfo info;
  std::vector<SectionRanges> own_ranges;
  std::vector<SectionRange> own_tagged_ranges;
  std::vector<EscortNodeRange> own_escort_ranges;
  std::vector<FieldStageSectionRanges> own_stage_ranges;
  std::vector<FieldHazardRanges> own_hazard_ranges;
  const std::vector<ObstacleNode> obstacle_index =
      IndexDiseaseObstacles(map_wz.root()["Obj"]);
  for (const WzProperty group : map_wz.root()["Map"]) {
    if (!group.name().starts_with("Map")) {
      continue;
    }
    for (const WzProperty image : group) {
      const std::optional<int32_t> field_id = ParseImageId(image.name());
      if (!field_id) {
        continue;
      }
      FieldTemplate field;
      field.field_id_ = *field_id;
      field.property_ = image;
      LoadInfo(field, image["info"]);
      SectionParser parser(*field_id, info.footholds_, info.ladder_ropes_,
                           info.portals_, info.lives_, info.reactors_,
                           info.areas_, info.seats_, info.direction_nodes_);
      own_ranges.push_back(parser.Parse(image));
      own_tagged_ranges.push_back(
          ParseFieldTaggedObjects(*field_id, image, info.tagged_objects_));
      own_escort_ranges.push_back(
          ParseFieldEscortNodes(*field_id, image, info.escort_nodes_));
      own_stage_ranges.push_back(ParseFieldStageSections(
          *field_id, image, info.tagged_object_regens_,
          info.mob_teleport_points_, info.no_skill_values_));
      own_hazard_ranges.push_back(
          {.buff_zones =
               ParseBuffZones(*field_id, image["BuffZone"], info.buff_zones_),
           .obstacles = ParseFieldObstacles(*field_id, image, obstacle_index,
                                            info.obstacles_),
           .field_attack_obj_spawns = ParseFieldAttackObjSpawns(
               *field_id, image["info"]["fieldAttackObj"],
               info.field_attack_obj_spawns_)});
      info.fields_.push_back(field);
    }
  }

  std::vector<size_t> order(info.fields_.size());
  for (size_t i = 0; i < order.size(); ++i) {
    order[i] = i;
  }
  std::ranges::sort(order, {},
                    [&](size_t i) { return info.fields_[i].field_id_; });
  std::vector<FieldTemplate> sorted;
  std::vector<SectionRanges> sorted_ranges;
  std::vector<SectionRange> sorted_tagged_ranges;
  sorted.reserve(order.size());
  sorted_ranges.reserve(order.size());
  sorted_tagged_ranges.reserve(order.size());
  for (const size_t i : order) {
    sorted.push_back(info.fields_[i]);
    sorted_ranges.push_back(own_ranges[i]);
    sorted_tagged_ranges.push_back(own_tagged_ranges[i]);
  }
  info.fields_ = std::move(sorted);

  for (size_t i = 0; i + 1 < info.fields_.size(); ++i) {
    if (info.fields_[i].field_id_ == info.fields_[i + 1].field_id_) {
      throw std::runtime_error(std::format("Map.wz field {} appears twice",
                                           info.fields_[i].field_id_));
    }
  }
  info.field_index_.Build(info.fields_, &FieldTemplate::field_id_);

  info.footholds_.shrink_to_fit();
  info.ladder_ropes_.shrink_to_fit();
  info.portals_.shrink_to_fit();
  info.lives_.shrink_to_fit();
  info.reactors_.shrink_to_fit();
  info.areas_.shrink_to_fit();
  info.seats_.shrink_to_fit();
  info.direction_nodes_.shrink_to_fit();
  info.tagged_objects_.shrink_to_fit();
  info.escort_nodes_.shrink_to_fit();
  info.tagged_object_regens_.shrink_to_fit();
  info.mob_teleport_points_.shrink_to_fit();
  info.no_skill_values_.shrink_to_fit();
  info.buff_zones_.shrink_to_fit();
  info.obstacles_.shrink_to_fit();
  info.field_attack_obj_spawns_.shrink_to_fit();
  for (size_t i = 0; i < info.fields_.size(); ++i) {
    FieldTemplate& field = info.fields_[i];
    SectionRanges ranges = sorted_ranges[i];
    SectionRange tagged_range = sorted_tagged_ranges[i];
    uint32_t target_index = util::FlatIntIndex::kNotFound;
    if (field.link_ != 0) {
      target_index = info.field_index_.Find(field.link_);
      if (target_index == util::FlatIntIndex::kNotFound) {
        throw std::runtime_error(
            std::format("Map.wz field {} links to missing field {}",
                        field.field_id_, field.link_));
      }
      field.link_property_ = info.fields_[target_index].property_;
      for (uint8_t section = 0; section < kSectionCount; ++section) {
        if (!ranges[section].present) {
          ranges[section] = sorted_ranges[target_index][section];
        }
      }
      if (!tagged_range.present) {
        tagged_range = sorted_tagged_ranges[target_index];
      }
      ++info.stats_.linked_fields;
    }
    field.footholds_ = SliceSection(info.footholds_, ranges[kFoothold]);
    field.ladder_ropes_ = SliceSection(info.ladder_ropes_, ranges[kLadderRope]);
    field.portals_ = SliceSection(info.portals_, ranges[kPortal]);
    field.lives_ = SliceSection(info.lives_, ranges[kLife]);
    field.reactors_ = SliceSection(info.reactors_, ranges[kReactor]);
    field.areas_ = SliceSection(info.areas_, ranges[kArea]);
    field.seats_ = SliceSection(info.seats_, ranges[kSeat]);
    field.direction_nodes_ =
        SliceSection(info.direction_nodes_, ranges[kDirectionInfo]);
    field.tagged_objects_ = SliceSection(info.tagged_objects_, tagged_range);
    EscortNodeRange escort = own_escort_ranges[order[i]];
    if (!escort.range.present &&
        target_index != util::FlatIntIndex::kNotFound) {
      escort = own_escort_ranges[order[target_index]];
    }
    field.escort_node_info_ = {
        .start = escort.start,
        .end = escort.end,
        .nodes = SliceSection(info.escort_nodes_, escort.range)};
    FieldStageSectionRanges stage = own_stage_ranges[order[i]];
    if (stage.regens.present) {
      ResolveTaggedObjectRegenFootholds(
          field.field_id_, field,
          std::span(info.tagged_object_regens_)
              .subspan(stage.regens.offset, stage.regens.count));
    }
    if (target_index != util::FlatIntIndex::kNotFound) {
      const FieldStageSectionRanges& linked =
          own_stage_ranges[order[target_index]];
      for (const auto member :
           {&FieldStageSectionRanges::regens,
            &FieldStageSectionRanges::mob_teleport_points,
            &FieldStageSectionRanges::no_skill_classes,
            &FieldStageSectionRanges::no_skill_skills,
            &FieldStageSectionRanges::only_use_skill_classes,
            &FieldStageSectionRanges::only_use_skill_skills,
            &FieldStageSectionRanges::permitted_skills}) {
        if (!(stage.*member).present) {
          stage.*member = linked.*member;
        }
      }
    }
    field.tagged_object_regens_ =
        SliceSection(info.tagged_object_regens_, stage.regens);
    field.mob_teleport_points_ =
        SliceSection(info.mob_teleport_points_, stage.mob_teleport_points);
    field.no_skill_ = {
        .classes = SliceSection(info.no_skill_values_, stage.no_skill_classes),
        .skills = SliceSection(info.no_skill_values_, stage.no_skill_skills)};
    field.only_use_skill_ = {
        .classes =
            SliceSection(info.no_skill_values_, stage.only_use_skill_classes),
        .skills =
            SliceSection(info.no_skill_values_, stage.only_use_skill_skills)};
    field.permitted_skills_ =
        SliceSection(info.no_skill_values_, stage.permitted_skills);
    FieldHazardRanges hazard = own_hazard_ranges[order[i]];
    if (target_index != util::FlatIntIndex::kNotFound) {
      const FieldHazardRanges& linked = own_hazard_ranges[order[target_index]];
      if (!hazard.buff_zones.present) {
        hazard.buff_zones = linked.buff_zones;
      }
      if (!hazard.obstacles.present) {
        hazard.obstacles = linked.obstacles;
      }
      if (!hazard.field_attack_obj_spawns.present) {
        hazard.field_attack_obj_spawns = linked.field_attack_obj_spawns;
      }
    }
    field.buff_zones_ = SliceSection(info.buff_zones_, hazard.buff_zones);
    field.obstacles_ = SliceSection(info.obstacles_, hazard.obstacles);
    if (hazard.field_attack_obj_spawns.present) {
      ResolveFieldAttackObjSpawns(
          field, std::span(info.field_attack_obj_spawns_)
                     .subspan(hazard.field_attack_obj_spawns.offset,
                              hazard.field_attack_obj_spawns.count));
    }
    field.field_attack_obj_spawns_ = SliceSection(
        info.field_attack_obj_spawns_, hazard.field_attack_obj_spawns);
  }

  info.stats_.fields = info.fields_.size();
  info.stats_.footholds = info.footholds_.size();
  info.stats_.ladder_ropes = info.ladder_ropes_.size();
  info.stats_.portals = info.portals_.size();
  info.stats_.lives = info.lives_.size();
  info.stats_.reactors = info.reactors_.size();
  info.stats_.areas = info.areas_.size();
  info.stats_.seats = info.seats_.size();
  info.stats_.direction_nodes = info.direction_nodes_.size();
  info.stats_.tagged_objects = info.tagged_objects_.size();
  info.stats_.escort_nodes = info.escort_nodes_.size();
  info.stats_.buff_zones = info.buff_zones_.size();
  info.stats_.obstacles = info.obstacles_.size();
  info.stats_.field_attack_obj_spawns = info.field_attack_obj_spawns_.size();

  for (const WzProperty world_map : map_wz.root()["WorldMap"]) {
    for (const WzProperty spot : world_map["MapList"]) {
      for (const WzProperty field : spot["mapNo"]) {
        info.world_map_fields_.push_back(field.GetInt());
      }
    }
  }
  std::ranges::sort(info.world_map_fields_);
  const auto duplicates = std::ranges::unique(info.world_map_fields_);
  info.world_map_fields_.erase(duplicates.begin(), duplicates.end());
  info.world_map_fields_.shrink_to_fit();
  return info;
}

bool FieldInfo::IsWorldMapField(const int32_t field_id) const {
  return std::ranges::binary_search(world_map_fields_, field_id);
}

const FieldTemplate* FieldInfo::GetField(const int32_t field_id) const {
  return field_index_.Lookup(fields_, field_id);
}

const FieldInfo& FieldInfo::Get() { return GameData::Get().field_info(); }

}  // namespace lonems::wz
