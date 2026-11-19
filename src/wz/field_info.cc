#include "wz/field_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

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

  [[nodiscard]] int16_t Short(WzProperty parent,
                              const std::string_view key) const {
    const int32_t value = parent.GetInt(key, 0);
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
      for (const WzProperty zmass : page) {
        for (const WzProperty foothold : zmass) {
          footholds_.push_back({
              .sn = ShortId(foothold),
              .page = ShortId(page),
              .zmass = ShortId(zmass),
              .prev = Short(foothold, "prev"),
              .next = Short(foothold, "next"),
              .x1 = Short(foothold, "x1"),
              .y1 = Short(foothold, "y1"),
              .x2 = Short(foothold, "x2"),
              .y2 = Short(foothold, "y2"),
              .piece = Short(foothold, "piece"),
              .force = Short(foothold, "force"),
              .drag = Short(foothold, "drag"),
              .cant_through = foothold.GetInt("cantThrough", 0) != 0,
              .forbid_fall_down = foothold.GetInt("forbidFallDown", 0) != 0,
          });
        }
      }
    }
  }

  void ParseLadderRopes(WzProperty dir) {
    for (const WzProperty entry : dir) {
      ladder_ropes_.push_back({
          .sn = RequireId(entry),
          .x = entry.GetInt("x", 0),
          .y1 = entry.GetInt("y1", 0),
          .y2 = entry.GetInt("y2", 0),
          .page = entry.GetInt("page", 0),
          .piece = entry.GetInt("piece", 0),
          .ladder = entry.GetInt("l", 0) != 0,
          .upper_foothold = entry.GetInt("uf", 0) != 0,
          .hide_eu = entry.GetInt("hideEU", 0) != 0,
          .mouse_only_eu = entry.GetInt("mouseOnlyEU", 0) != 0,
      });
    }
  }

  void ParsePortals(WzProperty dir) {
    for (const WzProperty entry : dir) {
      portals_.push_back({
          .sn = RequireId(entry),
          .name = entry["pn"].GetString(),
          .type = entry.GetInt("pt", 0),
          .x = entry.GetInt("x", 0),
          .y = entry.GetInt("y", 0),
          .target_field = entry.GetInt("tm", 0),
          .target_name = entry["tn"].GetString(),
          .script = entry["script"].GetString(),
          .image = entry["image"].GetString(),
          .reactor_name = entry["reactorName"].GetString(),
          .session_value = entry["sessionValue"].GetString(),
          .session_value_key = entry["sessionValueKey"].GetString(),
          .team_start_point = entry["teamStartPoint"].GetString(),
          .delay = entry.GetInt("delay", 0),
          .horizontal_impact = entry.GetInt("horizontalImpact", 0),
          .vertical_impact = entry.GetInt("verticalImpact", 0),
          .h_range = entry.GetInt("hRange", 0),
          .v_range = entry.GetInt("vRange", 0),
          .hide_tooltip = entry.GetInt("hideTooltip", 0) != 0,
          .only_once = entry.GetInt("onlyOnce", 0) != 0,
          .enchant_portal = entry.GetInt("enchantPortal", 0) != 0,
          .shown_at_minimap = entry.GetInt("shownAtMinimap", 0) != 0,
          .teleport = entry.GetInt("teleport", 0) != 0,
      });
    }
  }

  void AddLife(WzProperty entry) {
    const std::string_view type = entry["type"].GetString();
    if (type != "m" && type != "n") {
      Fail(std::format("life type \"{}\"", type), entry);
    }
    lives_.push_back({
        .type = type == "m" ? LifeType::kMob : LifeType::kNpc,
        .id = entry.GetInt("id", 0),
        .x = entry.GetInt("x", 0),
        .y = entry.GetInt("y", 0),
        .cy = entry.GetInt("cy", 0),
        .fh = entry.GetInt("fh", 0),
        .rx0 = entry.GetInt("rx0", 0),
        .rx1 = entry.GetInt("rx1", 0),
        .mob_time = entry.GetInt("mobTime", 0),
        .mob_alive_req = entry.GetInt("mobAliveReq", 0),
        .regen_start = entry.GetInt("regenStart", 0),
        .limited_name = entry["limitedname"].GetString(),
        .flip = entry.GetInt("f", 0) != 0,
        .hide = entry.GetInt("hide", 0) != 0,
        .mob_time_on_die = entry.GetInt("mobTimeOnDie", 0) != 0,
        .use_day = entry.GetInt("useDay", 0) != 0,
        .use_night = entry.GetInt("useNight", 0) != 0,
        .dummy = entry.GetInt("dummy", 0) != 0,
    });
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

constexpr auto kTaggedObjectLayerNames = std::to_array<std::string_view>(
    {"0", "1", "2", "3", "4", "5", "6", "7"});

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
      const std::string_view tag = object["tags"].GetString();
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
      tagged.push_back({.tag = tag,
                        .x = object.GetInt("x", 0),
                        .y = object.GetInt("y", 0)});
    }
  }
  range.count = tagged.size() - range.offset;
  return range;
}

}  // namespace

void FieldInfo::LoadInfo(FieldTemplate& field, WzProperty info) {
#define LONEMS_FIELD_INFO_LOAD(accessor, key) \
  field.accessor##_ = info.GetInt(key, 0);
  LONEMS_FIELD_INFO_INTS(LONEMS_FIELD_INFO_LOAD)
#undef LONEMS_FIELD_INFO_LOAD
#define LONEMS_FIELD_INFO_LOAD(accessor, key) \
  field.accessor##_ = info[key].GetDouble(0);
  LONEMS_FIELD_INFO_DOUBLES(LONEMS_FIELD_INFO_LOAD)
#undef LONEMS_FIELD_INFO_LOAD
#define LONEMS_FIELD_INFO_LOAD(accessor, key) \
  field.accessor##_ = info[key].GetString();
  LONEMS_FIELD_INFO_STRINGS(LONEMS_FIELD_INFO_LOAD)
#undef LONEMS_FIELD_INFO_LOAD
}

const StaticFoothold* FieldTemplate::GetFoothold(const int32_t sn) const {
  const auto found =
      std::ranges::lower_bound(footholds_, sn, {}, &StaticFoothold::sn);
  return found != footholds_.end() && found->sn == sn ? &*found : nullptr;
}

const DirectionNode* FieldTemplate::GetDirectionNode(
    const int32_t index) const {
  const auto found = std::ranges::lower_bound(direction_nodes_, index, {},
                                              &DirectionNode::index);
  return found != direction_nodes_.end() && std::cmp_equal(found->index, index)
             ? &*found
             : nullptr;
}

const Portal* FieldTemplate::GetPortalByName(
    const std::string_view name) const {
  const auto found = std::ranges::find(portals_, name, &Portal::name);
  return found != portals_.end() ? &*found : nullptr;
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
  for (const WzProperty group : map_wz.root()["Map"]) {
    if (!group.name().starts_with("Map")) {
      continue;
    }
    for (const WzProperty image : group) {
      std::string_view name = image.name();
      if (!name.ends_with(".img")) {
        continue;
      }
      name.remove_suffix(4);
      const std::optional<int32_t> field_id = util::ParseInt32(name);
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

  info.footholds_.shrink_to_fit();
  info.ladder_ropes_.shrink_to_fit();
  info.portals_.shrink_to_fit();
  info.lives_.shrink_to_fit();
  info.reactors_.shrink_to_fit();
  info.areas_.shrink_to_fit();
  info.seats_.shrink_to_fit();
  info.direction_nodes_.shrink_to_fit();
  info.tagged_objects_.shrink_to_fit();
  for (size_t i = 0; i < info.fields_.size(); ++i) {
    FieldTemplate& field = info.fields_[i];
    SectionRanges ranges = sorted_ranges[i];
    SectionRange tagged_range = sorted_tagged_ranges[i];
    if (field.link_ != 0) {
      const auto target = std::ranges::lower_bound(
          info.fields_, field.link_, {}, &FieldTemplate::field_id_);
      if (target == info.fields_.end() || target->field_id_ != field.link_) {
        throw std::runtime_error(
            std::format("Map.wz field {} links to missing field {}",
                        field.field_id_, field.link_));
      }
      const auto target_index =
          static_cast<size_t>(target - info.fields_.begin());
      field.link_property_ = target->property_;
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
  const auto found = std::ranges::lower_bound(fields_, field_id, {},
                                              &FieldTemplate::field_id_);
  return found != fields_.end() && found->field_id_ == field_id ? &*found
                                                                : nullptr;
}

const FieldInfo& FieldInfo::Get() { return GameData::Get().field_info(); }

}  // namespace lonems::wz
