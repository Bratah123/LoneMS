#include "wz/field_info.h"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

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
constexpr uint8_t kSectionCount = 7;

struct Range {
  uint32_t offset = 0;
  uint16_t count = 0;
  bool present = false;
};

using SectionRanges = std::array<Range, kSectionCount>;

struct FootholdMeta {
  uint32_t bin_base = 0;
  uint16_t bin_count = 0;
  int16_t left = 0;
  int16_t top = 0;
  int16_t right = 0;
  int16_t bottom = 0;
  bool dense_sns = false;
};

constexpr size_t kStrBgm = 0;
constexpr size_t kStrMapMark = 1;
constexpr size_t kStrOnUserEnter = 2;
constexpr size_t kStrOnFirstUserEnter = 3;
constexpr size_t kStrFieldScript = 4;

struct OwnMapMeta {
  double mob_rate = 0.0;
  std::array<uint32_t, 5> str_offsets{};
  SectionRanges ranges;
  FootholdMeta fh;
  int32_t field_limit = 0;
  int16_t sp_portal_index = -1;
};

static_assert(sizeof(detail::RareFieldInfo) % sizeof(uint64_t) == 0);
using RareBits =
    std::array<uint64_t, sizeof(detail::RareFieldInfo) / sizeof(uint64_t)>;

struct RareBitsHash {
  size_t operator()(const RareBits& b) const noexcept {
    uint64_t h = 0x9e3779b97f4a7c15ULL;
    for (const uint64_t w : b) {
      uint64_t x = w + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
      x ^= x >> 30;
      x *= 0xbf58476d1ce4e5b9ULL;
      x ^= x >> 27;
      x *= 0x94d049bb133111ebULL;
      x ^= x >> 31;
      h ^= x;
    }
    return static_cast<size_t>(h);
  }
};

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

uint32_t StringOffset(const std::string_view text, const char* string_base) {
  return text.empty() ? 0U : static_cast<uint32_t>(text.data() - string_base);
}

template <typename Narrow>
Narrow CheckedInfoNarrow(const int32_t value, const std::string_view key,
                         const int32_t field_id) {
  if (!std::in_range<Narrow>(value)) {
    throw std::runtime_error(
        std::format("Map.wz field {}: info/{}={} overflows narrowed type",
                    field_id, key, value));
  }
  return static_cast<Narrow>(value);
}

uint8_t CheckedInfoBit(const int32_t value, const std::string_view key,
                       const int32_t field_id) {
  if (value != 0 && value != 1) {
    throw std::runtime_error(
        std::format("Map.wz field {}: info/{}={} is not a 0/1 flag", field_id,
                    key, value));
  }
  return static_cast<uint8_t>(value);
}

class SectionParser {
 public:
  SectionParser(const int32_t field_id, std::vector<StaticFoothold>& footholds,
                std::vector<LadderOrRope>& ladder_ropes,
                std::vector<Portal>& portals, std::vector<FieldLife>& lives,
                std::vector<FieldReactor>& reactors,
                std::vector<AreaInfo>& areas, std::vector<FieldSeat>& seats)
      : field_id_(field_id),
        footholds_(footholds),
        ladder_ropes_(ladder_ropes),
        portals_(portals),
        lives_(lives),
        reactors_(reactors),
        areas_(areas),
        seats_(seats) {}

  SectionRanges Parse(const std::array<WzProperty, kSectionCount>& dirs) {
    SectionRanges ranges{};
    for (uint8_t section = 0; section < kSectionCount; ++section) {
      const WzProperty dir = dirs[section];
      if (!dir) {
        continue;
      }
      const size_t before = Size(section);
      ParseSection(section, dir);
      const size_t added = Size(section) - before;
      if (added > std::numeric_limits<uint16_t>::max()) {
        Fail("section count does not fit uint16", dir);
      }
      ranges[section] = {.offset = static_cast<uint32_t>(before),
                         .count = static_cast<uint16_t>(added),
                         .present = true};
    }
    const Range& footholds = ranges[kFoothold];
    std::ranges::sort(
        std::span(footholds_).subspan(footholds.offset, footholds.count), {},
        &StaticFoothold::sn);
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
      default:
        return seats_.size();
    }
  }

  void ParseSection(const uint8_t section, const WzProperty dir) {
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
      default:
        ParseSeats(dir);
        break;
    }
  }

  [[noreturn]] void Fail(const std::string_view what,
                         const WzProperty node) const {
    throw std::runtime_error(
        std::format("Map.wz field {}: {} at {}", field_id_, what, node.name()));
  }

  [[nodiscard]] int32_t RequireId(const WzProperty node) const {
    const std::optional<int32_t> id = ParseId(node.name());
    if (!id) {
      Fail("non-numeric name", node);
    }
    return *id;
  }

  template <typename Narrow>
  [[nodiscard]] Narrow NarrowValue(const int32_t value,
                                   const std::string_view key,
                                   const WzProperty parent) const {
    if (!std::in_range<Narrow>(value)) {
      Fail(std::format("{}={} overflows narrowed field", key, value), parent);
    }
    return static_cast<Narrow>(value);
  }

  [[nodiscard]] int16_t ShortId(const WzProperty node) const {
    const int32_t id = RequireId(node);
    if (id < 0 || id > std::numeric_limits<int16_t>::max()) {
      Fail("id does not fit int16", node);
    }
    return static_cast<int16_t>(id);
  }

  void ParseFootholds(const WzProperty dir) {
    for (const WzProperty page : dir) {
      const uint8_t page_id =
          NarrowValue<uint8_t>(RequireId(page), "page", page);
      for (const WzProperty zmass : page) {
        const int16_t zmass_id = ShortId(zmass);
        for (const WzProperty foothold : zmass) {
          StaticFoothold fh;
          fh.sn = ShortId(foothold);
          fh.page = page_id;
          fh.zmass = zmass_id;
          for (const WzProperty prop : foothold) {
            const std::string_view key = prop.name();
            switch (key.size()) {
              case 2:
                if (key == "x1") {
                  fh.x1 = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                } else if (key == "y1") {
                  fh.y1 = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                } else if (key == "x2") {
                  fh.x2 = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                } else if (key == "y2") {
                  fh.y2 = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                }
                break;
              case 4:
                if (key == "prev") {
                  fh.prev = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                } else if (key == "next") {
                  fh.next = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                } else if (key == "drag") {
                  fh.drag = NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                }
                break;
              case 5:
                if (key == "piece") {
                  fh.piece =
                      NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                } else if (key == "force") {
                  fh.force =
                      NarrowValue<int16_t>(prop.GetInt(0), key, foothold);
                }
                break;
              case 11:
                if (key == "cantThrough") {
                  fh.cant_through = prop.GetInt(0) != 0;
                }
                break;
              case 14:
                if (key == "forbidFallDown") {
                  fh.forbid_fall_down = prop.GetInt(0) != 0;
                }
                break;
              default:
                break;
            }
          }
          footholds_.push_back(fh);
        }
      }
    }
  }

  void ParseLadderRopes(const WzProperty dir) {
    for (const WzProperty entry : dir) {
      LadderOrRope lr;
      lr.sn = NarrowValue<int16_t>(RequireId(entry), "sn", entry);
      for (const WzProperty prop : entry) {
        const std::string_view key = prop.name();
        switch (key.size()) {
          case 1:
            if (key[0] == 'x') {
              lr.x = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key[0] == 'l') {
              lr.ladder = prop.GetInt(0) != 0;
            }
            break;
          case 2:
            if (key == "y1") {
              lr.y1 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key == "y2") {
              lr.y2 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key == "uf") {
              lr.upper_foothold = prop.GetInt(0) != 0;
            }
            break;
          case 4:
            if (key == "page") {
              lr.page = NarrowValue<uint8_t>(prop.GetInt(0), key, entry);
            }
            break;
          case 5:
            if (key == "piece") {
              lr.piece = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            }
            break;
          case 6:
            if (key == "hideEU") {
              lr.hide_eu = prop.GetInt(0) != 0;
            }
            break;
          case 11:
            if (key == "mouseOnlyEU") {
              lr.mouse_only_eu = prop.GetInt(0) != 0;
            }
            break;
          default:
            break;
        }
      }
      ladder_ropes_.push_back(lr);
    }
  }

  void ParsePortals(const WzProperty dir) {
    for (const WzProperty entry : dir) {
      Portal p;
      p.sn = NarrowValue<int16_t>(RequireId(entry), "sn", entry);
      for (const WzProperty prop : entry) {
        const std::string_view key = prop.name();
        switch (key.size()) {
          case 1:
            if (key[0] == 'x') {
              p.x = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key[0] == 'y') {
              p.y = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            }
            break;
          case 2:
            if (key == "pn") {
              p.name = WzStringView::FromPackageString(prop.GetString());
            } else if (key == "pt") {
              p.type = NarrowValue<uint8_t>(prop.GetInt(0), key, entry);
            } else if (key == "tm") {
              p.target_field = prop.GetInt(0);
            } else if (key == "tn") {
              p.target_name = WzStringView::FromPackageString(prop.GetString());
            }
            break;
          case 6:
            if (key == "script") {
              p.script = WzStringView::FromPackageString(prop.GetString());
            } else if (key == "hRange") {
              p.h_range = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key == "vRange") {
              p.v_range = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            }
            break;
          case 8:
            if (key == "onlyOnce") {
              p.only_once = prop.GetInt(0) != 0;
            } else if (key == "teleport") {
              p.teleport = prop.GetInt(0) != 0;
            }
            break;
          case 11:
            if (key == "hideTooltip") {
              p.hide_tooltip = prop.GetInt(0) != 0;
            }
            break;
          case 13:
            if (key == "enchantPortal") {
              p.enchant_portal = prop.GetInt(0) != 0;
            }
            break;
          case 14:
            if (key == "shownAtMinimap") {
              p.shown_at_minimap = prop.GetInt(0) != 0;
            }
            break;
          default:
            break;
        }
      }
      portals_.push_back(p);
    }
  }

  bool TryAddLife(const WzProperty entry, const bool require_type) {
    FieldLife life;
    std::string_view type_str;
    bool has_type = false;
    for (const WzProperty prop : entry) {
      const std::string_view key = prop.name();
      switch (key.size()) {
        case 1:
          if (key[0] == 'x') {
            life.x = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
          } else if (key[0] == 'y') {
            life.y = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
          } else if (key[0] == 'f') {
            life.flip = prop.GetInt(0) != 0;
          }
          break;
        case 2:
          if (key == "id") {
            life.id = prop.GetInt(0);
          } else if (key == "cy") {
            life.cy = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
          } else if (key == "fh") {
            life.fh = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
          }
          break;
        case 3:
          if (key == "rx0") {
            life.rx0 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
          } else if (key == "rx1") {
            life.rx1 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
          }
          break;
        case 4:
          if (key == "type") {
            has_type = true;
            type_str = prop.GetString();
          } else if (key == "hide") {
            life.hide = prop.GetInt(0) != 0;
          }
          break;
        case 5:
          if (key == "dummy") {
            life.dummy = prop.GetInt(0) != 0;
          }
          break;
        case 6:
          if (key == "useDay") {
            life.use_day = prop.GetInt(0) != 0;
          }
          break;
        case 7:
          if (key == "mobTime") {
            life.mob_time = prop.GetInt(0);
          }
          break;
        case 8:
          if (key == "useNight") {
            life.use_night = prop.GetInt(0) != 0;
          }
          break;
        case 10:
          if (key == "regenStart") {
            life.regen_start = prop.GetInt(0);
          }
          break;
        case 11:
          if (key == "mobAliveReq") {
            life.mob_alive_req = prop.GetInt(0);
          } else if (key == "limitedname") {
            life.limited_name = WzStringView::FromPackageString(prop.GetString());
          }
          break;
        case 12:
          if (key == "mobTimeOnDie") {
            life.mob_time_on_die = prop.GetInt(0) != 0;
          }
          break;
        default:
          break;
      }
    }
    if (!has_type && !require_type) {
      return false;
    }
    if (type_str != "m" && type_str != "n") {
      Fail(std::format("life type \"{}\"", type_str), entry);
    }
    life.type = type_str == "m" ? LifeType::kMob : LifeType::kNpc;
    lives_.push_back(life);
    return true;
  }

  // life/isCategory=1 maps group their spawns one level deeper
  void ParseLives(const WzProperty dir) {
    for (const WzProperty entry : dir) {
      if (entry.type() != WzNodeType::kDirectory) {
        continue;
      }
      if (TryAddLife(entry, false)) {
        continue;
      }
      for (const WzProperty nested : entry) {
        if (nested.type() == WzNodeType::kDirectory) {
          static_cast<void>(TryAddLife(nested, true));
        }
      }
    }
  }

  void ParseReactors(const WzProperty dir) {
    for (const WzProperty entry : dir) {
      FieldReactor r;
      for (const WzProperty prop : entry) {
        const std::string_view key = prop.name();
        switch (key.size()) {
          case 1:
            if (key[0] == 'x') {
              r.x = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key[0] == 'y') {
              r.y = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key[0] == 'f') {
              r.flip = prop.GetInt(0) != 0;
            }
            break;
          case 2:
            if (key == "id") {
              r.id = prop.GetInt(0);
            }
            break;
          case 4:
            if (key == "name") {
              r.name = WzStringView::FromPackageString(prop.GetString());
            }
            break;
          case 11:
            if (key == "reactorTime") {
              r.reactor_time = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            }
            break;
          case 13:
            if (key == "phantomForest") {
              r.phantom_forest = prop.GetInt(0) != 0;
            }
            break;
          default:
            break;
        }
      }
      reactors_.push_back(r);
    }
  }

  void ParseAreas(const WzProperty dir) {
    for (const WzProperty entry : dir) {
      AreaInfo area;
      area.name = WzStringView::FromPackageString(entry.name());
      for (const WzProperty prop : entry) {
        const std::string_view key = prop.name();
        switch (key.size()) {
          case 2:
            if (key == "x1") {
              area.x1 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key == "y1") {
              area.y1 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key == "x2") {
              area.x2 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            } else if (key == "y2") {
              area.y2 = NarrowValue<int16_t>(prop.GetInt(0), key, entry);
            }
            break;
          case 4:
            if (key == "team") {
              area.team = WzStringView::FromPackageString(prop.GetString());
            }
            break;
          default:
            break;
        }
      }
      areas_.push_back(area);
    }
  }

  void ParseSeats(const WzProperty dir) {
    for (const WzProperty entry : dir) {
      const std::optional<int32_t> sn = ParseId(entry.name());
      if (sn && entry.type() == WzNodeType::kVector) {
        seats_.push_back({.sn = *sn, .position = entry.GetVector()});
      }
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
};

FootholdMeta BuildFootholdMeta(const int32_t field_id,
                               const std::span<const StaticFoothold> fhs,
                               std::vector<uint32_t>& fh_bin_offsets,
                               std::vector<uint16_t>& fh_bin_indices,
                               std::vector<uint32_t>& bin_counts,
                               std::vector<uint32_t>& bin_write) {
  FootholdMeta meta;
  if (fhs.empty()) {
    return meta;
  }

  int16_t left = std::numeric_limits<int16_t>::max();
  int16_t right = std::numeric_limits<int16_t>::min();
  int16_t top = std::numeric_limits<int16_t>::max();
  int16_t bottom = std::numeric_limits<int16_t>::min();
  bool dense_sns = true;
  const int32_t first_sn = fhs.front().sn;
  for (size_t i = 0; i < fhs.size(); ++i) {
    const StaticFoothold& fh = fhs[i];
    left = std::min({left, fh.x1, fh.x2});
    right = std::max({right, fh.x1, fh.x2});
    top = std::min({top, fh.y1, fh.y2});
    bottom = std::max({bottom, fh.y1, fh.y2});
    if (int64_t{fh.sn} != int64_t{first_sn} + static_cast<int64_t>(i)) {
      dense_sns = false;
    }
  }
  meta.left = left;
  meta.top = top;
  meta.right = right;
  meta.bottom = bottom;
  meta.dense_sns = dense_sns;

  constexpr uint32_t kShift = FieldTemplate::kFootholdBinShift;
  const auto num_bins = static_cast<uint32_t>(
                            static_cast<uint64_t>(int64_t{right} - left) >>
                            kShift) +
                        1U;
  if (num_bins > std::numeric_limits<uint16_t>::max()) {
    throw std::runtime_error(std::format(
        "Map.wz field {}: foothold bin count overflows uint16", field_id));
  }
  bin_counts.assign(num_bins, 0U);
  size_t total_overlaps = 0;
  for (const StaticFoothold& fh : fhs) {
    if (fh.x1 == fh.x2) {
      continue;
    }
    const auto [lx, rx] = std::minmax(fh.x1, fh.x2);
    const auto b0 = static_cast<uint32_t>(
        static_cast<uint64_t>(int64_t{lx} - left) >> kShift);
    const auto b1 = static_cast<uint32_t>(
        static_cast<uint64_t>(int64_t{rx} - left) >> kShift);
    for (uint32_t b = b0; b <= b1; ++b) {
      ++bin_counts[b];
    }
    total_overlaps += static_cast<size_t>(b1 - b0) + 1;
  }
  if (total_overlaps == 0) {
    return meta;
  }

  const auto bin_base = static_cast<uint32_t>(fh_bin_offsets.size());
  fh_bin_offsets.resize(bin_base + num_bins + 1);
  bin_write.resize(num_bins);
  auto cur = static_cast<uint32_t>(fh_bin_indices.size());
  for (uint32_t b = 0; b < num_bins; ++b) {
    fh_bin_offsets[bin_base + b] = cur;
    bin_write[b] = cur;
    cur += bin_counts[b];
  }
  fh_bin_offsets[bin_base + num_bins] = cur;
  fh_bin_indices.resize(cur);

  // Strictly ascending loop over template foothold order preserves first-in-WZ
  // equal-Y tie-breaking in every X-column bin.
  for (size_t i = 0; i < fhs.size(); ++i) {
    const StaticFoothold& fh = fhs[i];
    if (fh.x1 == fh.x2) {
      continue;
    }
    const auto [lx, rx] = std::minmax(fh.x1, fh.x2);
    const auto b0 = static_cast<uint32_t>(
        static_cast<uint64_t>(int64_t{lx} - left) >> kShift);
    const auto b1 = static_cast<uint32_t>(
        static_cast<uint64_t>(int64_t{rx} - left) >> kShift);
    for (uint32_t b = b0; b <= b1; ++b) {
      fh_bin_indices[bin_write[b]++] = static_cast<uint16_t>(i);
    }
  }
  meta.bin_base = bin_base;
  meta.bin_count = static_cast<uint16_t>(num_bins);
  return meta;
}

int16_t FindStartPortalIndex(const std::span<const Portal> portals) {
  for (size_t i = 0; i < portals.size(); ++i) {
    if (portals[i].name == "sp") {
      return static_cast<int16_t>(i);
    }
  }
  return -1;
}

struct ImageEntry {
  int32_t field_id = 0;
  WzProperty image;
};

struct ParseChunk {
  std::vector<FieldTemplate> fields;
  std::vector<OwnMapMeta> meta;
  std::vector<StaticFoothold> footholds;
  std::vector<LadderOrRope> ladder_ropes;
  std::vector<Portal> portals;
  std::vector<FieldLife> lives;
  std::vector<FieldReactor> reactors;
  std::vector<AreaInfo> areas;
  std::vector<FieldSeat> seats;
  std::vector<detail::RareFieldInfo> rare;
  std::vector<uint32_t> fh_bin_offsets;
  std::vector<uint16_t> fh_bin_indices;
};

template <typename T>
void AppendAll(std::vector<T>& dst, const std::vector<T>& src) {
  dst.insert(dst.end(), src.begin(), src.end());
}

}  // namespace

void FieldInfo::LoadInfo(FieldTemplate& field, detail::RareFieldInfo& rare,
                         bool& has_rare, double& mob_rate, int32_t& field_limit,
                         std::array<uint32_t, 5>& str_offsets,
                         const WzProperty info, const char* string_base) {
  const int32_t id = field.field_id_;
  const auto set_flag = [&](const FieldTemplate::FlagBit bit,
                            const WzProperty child,
                            const std::string_view key) {
    const uint32_t mask = uint32_t{1} << std::to_underlying(bit);
    if (CheckedInfoBit(child.GetInt(0), key, id) != 0) {
      field.flags_ |= mask;
    } else {
      field.flags_ &= ~mask;
    }
  };
  const auto set_rare_int = [&](int32_t& dst, const WzProperty child) {
    const int32_t v = child.GetInt(0);
    dst = v;
    if (v != 0) {
      has_rare = true;
    }
  };
  const auto set_rare_str = [&](uint32_t& dst, const WzProperty child) {
    const uint32_t off = StringOffset(child.GetString(), string_base);
    dst = off;
    if (off != 0) {
      has_rare = true;
    }
  };
  using B = FieldTemplate::FlagBit;

  for (const WzProperty child : info) {
    const std::string_view key = child.name();
    switch (key.size()) {
      case 2:
        if (key == "fs") {
          const double v = child.GetDouble(0);
          rare.fs = v;
          if (v != 0.0) {
            has_rare = true;
          }
        }
        break;
      case 3:
        if (key == "fly") {
          set_flag(B::kFly, child, key);
        } else if (key == "bgm") {
          str_offsets[kStrBgm] = StringOffset(child.GetString(), string_base);
        }
        break;
      case 4:
        if (key == "town") {
          set_flag(B::kTown, child, key);
        } else if (key == "swim") {
          set_flag(B::kSwim, child, key);
        } else if (key == "link") {
          field.link_ = child.GetInt(0);
        }
        break;
      case 5:
        if (key == "cloud") {
          set_flag(B::kCloud, child, key);
        } else if (key == "VRTop") {
          field.vr_top_ = CheckedInfoNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "decHP") {
          set_rare_int(rare.dec_hp, child);
        } else if (key == "decMP") {
          set_rare_int(rare.dec_mp, child);
        } else if (key == "LBTop") {
          set_rare_int(rare.lb_top, child);
        }
        break;
      case 6:
        if (key == "VRLeft") {
          field.vr_left_ = CheckedInfoNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "LBSide") {
          set_rare_int(rare.lb_side, child);
        } else if (key == "decHPr") {
          set_rare_int(rare.dec_hp_r, child);
        } else if (key == "incMPr") {
          set_rare_int(rare.inc_mp_r, child);
        } else if (key == "effect") {
          set_rare_str(rare.effect_offset, child);
        }
        break;
      case 7:
        if (key == "version") {
          const auto v = static_cast<uint8_t>(
              CheckedInfoNarrow<int8_t>(child.GetInt(0), key, id));
          field.flags_ = (field.flags_ & 0x00ffffffU) |
                         (static_cast<uint32_t>(v) << FieldTemplate::kVersionShift);
        } else if (key == "VRRight") {
          field.vr_right_ =
              CheckedInfoNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "mobRate") {
          mob_rate = child.GetDouble(0);
        } else if (key == "mapMark") {
          str_offsets[kStrMapMark] =
              StringOffset(child.GetString(), string_base);
        } else if (key == "noChair") {
          set_flag(B::kNoChair, child, key);
        } else if (key == "lvLimit") {
          set_rare_int(rare.lv_limit, child);
        } else if (key == "mapDesc") {
          set_rare_str(rare.map_desc_offset, child);
        } else if (key == "decRate") {
          set_rare_int(rare.dec_rate, child);
        } else if (key == "timeout") {
          set_rare_int(rare.timeout, child);
        } else if (key == "barrier") {
          set_rare_int(rare.barrier, child);
        } else if (key == "mapName") {
          set_rare_str(rare.map_name_offset, child);
        }
        break;
      case 8:
        if (key == "VRBottom") {
          field.vr_bottom_ =
              CheckedInfoNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "noMapCmd") {
          set_flag(B::kNoMapCmd, child, key);
        } else if (key == "LBBottom") {
          set_rare_int(rare.lb_bottom, child);
        } else if (key == "recovery") {
          field.flags_ |= (uint32_t{1} << std::to_underlying(B::kHasRecovery));
          const double v = child.GetDouble(0);
          rare.recovery = v;
          if (v != 0.0) {
            has_rare = true;
          }
        } else if (key == "everlast") {
          set_flag(B::kEverlast, child, key);
        } else if (key == "timeLeft") {
          set_rare_int(rare.time_left, child);
        }
        break;
      case 9:
        if (key == "returnMap") {
          field.return_map_ = child.GetInt(0);
        } else if (key == "fieldType") {
          field.field_type_ =
              CheckedInfoNarrow<int16_t>(child.GetInt(0), key, id);
        } else if (key == "partyOnly") {
          set_flag(B::kPartyOnly, child, key);
        } else if (key == "timeLimit") {
          set_rare_int(rare.time_limit, child);
        } else if (key == "moveLimit") {
          set_rare_int(rare.move_limit, child);
        } else if (key == "forceJump") {
          set_rare_int(rare.force_jump, child);
        }
        break;
      case 10:
        if (key == "fieldLimit") {
          field_limit = child.GetInt(0);
        } else if (key == "standAlone") {
          set_flag(B::kStandAlone, child, key);
        } else if (key == "deathCount") {
          set_rare_int(rare.death_count, child);
        } else if (key == "forceSpeed") {
          set_rare_int(rare.force_speed, child);
        } else if (key == "largeSplit") {
          set_rare_int(rare.large_split, child);
        } else if (key == "dropExpire") {
          set_rare_int(rare.drop_expire, child);
        } else if (key == "noRegenMap") {
          set_flag(B::kNoRegenMap, child, key);
        } else if (key == "streetName") {
          set_rare_str(rare.street_name_offset, child);
        }
        break;
      case 11:
        if (key == "hideMinimap") {
          set_flag(B::kHideMinimap, child, key);
        } else if (key == "onUserEnter") {
          str_offsets[kStrOnUserEnter] =
              StringOffset(child.GetString(), string_base);
        } else if (key == "fieldScript") {
          str_offsets[kStrFieldScript] =
              StringOffset(child.GetString(), string_base);
        } else if (key == "partyBonusR") {
          set_rare_int(rare.party_bonus_r, child);
        } else if (key == "quarterView") {
          set_flag(B::kQuarterView, child, key);
        } else if (key == "decInterval") {
          set_rare_int(rare.dec_interval, child);
        } else if (key == "protectItem") {
          set_rare_int(rare.protect_item, child);
        } else if (key == "incInterval") {
          set_rare_int(rare.inc_interval, child);
        } else if (key == "lvForceMove") {
          set_rare_int(rare.lv_force_move, child);
        } else if (key == "ridingField") {
          set_rare_int(rare.riding_field, child);
        } else if (key == "loginReturn") {
          set_rare_int(rare.login_return, child);
        }
        break;
      case 12:
        if (key == "forcedReturn") {
          field.forced_return_ = child.GetInt(0);
        } else if (key == "fieldSubType") {
          set_rare_int(rare.field_sub_type, child);
        } else if (key == "personalShop") {
          set_flag(B::kPersonalShop, child, key);
        }
        break;
      case 13:
        if (key == "soulFieldType") {
          set_rare_int(rare.soul_field_type, child);
        } else if (key == "protectSetKey") {
          set_rare_int(rare.protect_set_key, child);
        } else if (key == "entrustedShop") {
          set_flag(B::kEntrustedShop, child, key);
        }
        break;
      case 14:
        if (key == "reviveCurField") {
          set_flag(B::kReviveCurField, child, key);
        } else if (key == "reactorShuffle") {
          set_flag(B::kReactorShuffle, child, key);
        } else if (key == "expeditionOnly") {
          set_flag(B::kExpeditionOnly, child, key);
        }
        break;
      case 15:
        if (key == "partyStandAlone") {
          set_flag(B::kPartyStandAlone, child, key);
        } else if (key == "needSkillForFly") {
          set_flag(B::kNeedSkillForFly, child, key);
        }
        break;
      case 16:
        if (key == "onFirstUserEnter") {
          str_offsets[kStrOnFirstUserEnter] =
              StringOffset(child.GetString(), string_base);
        } else if (key == "fixedMobCapacity") {
          set_rare_int(rare.fixed_mob_capacity, child);
        }
        break;
      case 17:
        if (key == "limitSpeedAndJump") {
          set_flag(B::kLimitSpeedAndJump, child, key);
        } else if (key == "createMobInterval") {
          set_rare_int(rare.create_mob_interval, child);
        }
        break;
      case 19:
        if (key == "consumeItemCoolTime") {
          set_rare_int(rare.consume_item_cool_time, child);
        }
        break;
      default:
        break;
    }
  }
}

const StaticFoothold* FieldTemplate::FindFootholdSlow(
    const int32_t sn) const noexcept {
  const std::span<const StaticFoothold> fhs = footholds();
  const auto found = std::ranges::lower_bound(fhs, sn, {}, &StaticFoothold::sn);
  return found != fhs.end() && found->sn == sn ? &*found : nullptr;
}

const Portal* FieldTemplate::FindPortalByNameSlow(
    const std::string_view name) const noexcept {
  for (const Portal& portal : portals()) {
    if (portal.name == name) {
      return &portal;
    }
  }
  return nullptr;
}

FieldInfo FieldInfo::Load(const WzPackage& map_wz) {
  FieldInfo info;
  info.data_ = std::make_unique<detail::FieldInfoData>();
  detail::FieldInfoData& data = *info.data_;
  data.package = &map_wz;
  data.rare.emplace_back();        // index 0 is the default RareFieldInfo
  data.geometries.emplace_back();  // index 0 is the empty FieldGeometry
  data.mob_rates.push_back(0.0);   // index 0 is default 0.0
  data.field_limits.push_back(0);  // index 0 is default 0
  data.str_offsets.push_back(0U);  // index 0 is empty string

  const char* const string_base =
      map_wz.node_count() != 0 ? map_wz.string(0).data() : nullptr;

  std::vector<ImageEntry> images;
  images.reserve(16000);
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
      const std::optional<int32_t> field_id = ParseId(name);
      if (!field_id) {
        continue;
      }
      images.push_back({.field_id = *field_id, .image = image});
    }
  }

  std::ranges::sort(images, {}, &ImageEntry::field_id);
  for (size_t i = 0; i + 1 < images.size(); ++i) {
    if (images[i].field_id == images[i + 1].field_id) {
      throw std::runtime_error(std::format("Map.wz field {} appears twice",
                                           images[i].field_id));
    }
  }

  const size_t total_fields = images.size();
  size_t worker_count = 0;
  if (total_fields >= 64) {
    const unsigned hw = std::thread::hardware_concurrency();
    worker_count = std::min<size_t>(
        total_fields, std::clamp<size_t>(hw == 0 ? 4 : hw, 1, 16));
  } else if (total_fields != 0) {
    worker_count = 1;
  }

  std::vector<ParseChunk> chunks(worker_count);
  std::exception_ptr worker_error;
  std::mutex error_mutex;

  const auto run_chunk = [&](const size_t c) {
    try {
      const size_t begin = (c * total_fields) / worker_count;
      const size_t end = ((c + 1) * total_fields) / worker_count;
      ParseChunk& chunk = chunks[c];
      const size_t n = end - begin;
      chunk.fields.reserve(n);
      chunk.meta.reserve(n);

      std::vector<uint32_t> bin_counts;
      std::vector<uint32_t> bin_write;

      for (size_t idx = begin; idx < end; ++idx) {
        const ImageEntry& entry = images[idx];
        WzProperty info_dir;
        std::array<WzProperty, kSectionCount> section_dirs{};
        for (const WzProperty child : entry.image) {
          const std::string_view key = child.name();
          switch (key.size()) {
            case 4:
              if (key == "info") {
                info_dir = child;
              } else if (key == "life") {
                section_dirs[kLife] = child;
              } else if (key == "area") {
                section_dirs[kArea] = child;
              } else if (key == "seat") {
                section_dirs[kSeat] = child;
              }
              break;
            case 6:
              if (key == "portal") {
                section_dirs[kPortal] = child;
              }
              break;
            case 7:
              if (key == "reactor") {
                section_dirs[kReactor] = child;
              }
              break;
            case 8:
              if (key == "foothold") {
                section_dirs[kFoothold] = child;
              }
              break;
            case 10:
              if (key == "ladderRope") {
                section_dirs[kLadderRope] = child;
              }
              break;
            default:
              break;
          }
        }

        FieldTemplate field;
        field.data_ = &data;
        field.field_id_ = entry.field_id;
        OwnMapMeta meta;
        detail::RareFieldInfo rare;
        bool has_rare = false;
        if (info_dir.valid()) {
          LoadInfo(field, rare, has_rare, meta.mob_rate, meta.field_limit,
                   meta.str_offsets, info_dir, string_base);
        }
        if (has_rare) {
          if (chunk.rare.size() >= std::numeric_limits<uint16_t>::max()) {
            throw std::runtime_error("Map.wz chunk rare table exceeded uint16");
          }
          // Local 1-based rare index within chunk; interned during merge.
          field.rare_index_ = static_cast<uint16_t>(chunk.rare.size() + 1);
          chunk.rare.push_back(rare);
        }

        SectionParser parser(entry.field_id, chunk.footholds,
                             chunk.ladder_ropes, chunk.portals, chunk.lives,
                             chunk.reactors, chunk.areas, chunk.seats);
        meta.ranges = parser.Parse(section_dirs);
        if (meta.ranges[kFoothold].present) {
          meta.fh = BuildFootholdMeta(
              entry.field_id,
              std::span(chunk.footholds)
                  .subspan(meta.ranges[kFoothold].offset,
                           meta.ranges[kFoothold].count),
              chunk.fh_bin_offsets, chunk.fh_bin_indices, bin_counts,
              bin_write);
        }
        if (meta.ranges[kPortal].present) {
          meta.sp_portal_index = FindStartPortalIndex(
              std::span(chunk.portals)
                  .subspan(meta.ranges[kPortal].offset,
                           meta.ranges[kPortal].count));
        }
        chunk.fields.push_back(field);
        chunk.meta.push_back(meta);
      }
    } catch (...) {
      const std::scoped_lock lock(error_mutex);
      if (!worker_error) {
        worker_error = std::current_exception();
      }
    }
  };

  if (worker_count <= 1) {
    if (worker_count == 1) {
      run_chunk(0);
    }
  } else {
    std::vector<std::jthread> workers;
    workers.reserve(worker_count - 1);
    for (size_t c = 1; c < worker_count; ++c) {
      workers.emplace_back(run_chunk, c);
    }
    run_chunk(0);
  }
  if (worker_error) {
    std::rethrow_exception(worker_error);
  }

  size_t total_fh = 0;
  size_t total_lr = 0;
  size_t total_portals = 0;
  size_t total_lives = 0;
  size_t total_reactors = 0;
  size_t total_areas = 0;
  size_t total_seats = 0;
  size_t total_bin_offsets = 0;
  size_t total_bin_indices = 0;
  for (const ParseChunk& chunk : chunks) {
    total_fh += chunk.footholds.size();
    total_lr += chunk.ladder_ropes.size();
    total_portals += chunk.portals.size();
    total_lives += chunk.lives.size();
    total_reactors += chunk.reactors.size();
    total_areas += chunk.areas.size();
    total_seats += chunk.seats.size();
    total_bin_offsets += chunk.fh_bin_offsets.size();
    total_bin_indices += chunk.fh_bin_indices.size();
  }

  info.fields_.reserve(total_fields);
  info.field_ids_.reserve(total_fields);
  std::vector<OwnMapMeta> own_meta;
  own_meta.reserve(total_fields);

  data.footholds.reserve(total_fh);
  data.ladder_ropes.reserve(total_lr);
  data.portals.reserve(total_portals);
  data.lives.reserve(total_lives);
  data.reactors.reserve(total_reactors);
  data.areas.reserve(total_areas);
  data.seats.reserve(total_seats);
  data.fh_bin_offsets.reserve(total_bin_offsets);
  data.fh_bin_indices.reserve(total_bin_indices);

  std::unordered_map<RareBits, uint16_t, RareBitsHash> rare_intern;
  rare_intern.reserve(1024);
  rare_intern.emplace(std::bit_cast<RareBits>(data.rare[0]), uint16_t{0});

  std::unordered_map<uint64_t, uint16_t> mob_rate_intern;
  mob_rate_intern.reserve(128);
  mob_rate_intern.emplace(std::bit_cast<uint64_t>(0.0), uint16_t{0});

  std::unordered_map<int32_t, uint16_t> field_limit_intern;
  field_limit_intern.reserve(1024);
  field_limit_intern.emplace(int32_t{0}, uint16_t{0});

  std::unordered_map<uint32_t, uint16_t> str_intern;
  str_intern.reserve(4096);
  str_intern.emplace(uint32_t{0}, uint16_t{0});

  const auto intern_str = [&](const uint32_t offset) -> uint16_t {
    if (offset == 0U) {
      return 0;
    }
    const auto [it, inserted] =
        str_intern.try_emplace(offset, static_cast<uint16_t>(0));
    if (inserted) {
      if (data.str_offsets.size() > std::numeric_limits<uint16_t>::max()) {
        throw std::runtime_error("Map.wz info string table exceeded uint16");
      }
      it->second = static_cast<uint16_t>(data.str_offsets.size());
      data.str_offsets.push_back(offset);
    }
    return it->second;
  };

  for (ParseChunk& chunk : chunks) {
    const std::array<uint32_t, kSectionCount> sec_base{
        static_cast<uint32_t>(data.footholds.size()),
        static_cast<uint32_t>(data.ladder_ropes.size()),
        static_cast<uint32_t>(data.portals.size()),
        static_cast<uint32_t>(data.lives.size()),
        static_cast<uint32_t>(data.reactors.size()),
        static_cast<uint32_t>(data.areas.size()),
        static_cast<uint32_t>(data.seats.size()),
    };
    const auto bin_off_base = static_cast<uint32_t>(data.fh_bin_offsets.size());
    const auto bin_idx_base = static_cast<uint32_t>(data.fh_bin_indices.size());

    AppendAll(data.footholds, chunk.footholds);
    AppendAll(data.ladder_ropes, chunk.ladder_ropes);
    AppendAll(data.portals, chunk.portals);
    AppendAll(data.lives, chunk.lives);
    AppendAll(data.reactors, chunk.reactors);
    AppendAll(data.areas, chunk.areas);
    AppendAll(data.seats, chunk.seats);
    for (const uint32_t off : chunk.fh_bin_offsets) {
      data.fh_bin_offsets.push_back(off + bin_idx_base);
    }
    AppendAll(data.fh_bin_indices, chunk.fh_bin_indices);

    for (size_t i = 0; i < chunk.fields.size(); ++i) {
      FieldTemplate& field = chunk.fields[i];
      OwnMapMeta& meta = chunk.meta[i];
      if (field.rare_index_ != 0) {
        const detail::RareFieldInfo& rare = chunk.rare[field.rare_index_ - 1];
        const auto [it, inserted] = rare_intern.try_emplace(
            std::bit_cast<RareBits>(rare), uint16_t{0});
        if (inserted) {
          if (data.rare.size() > std::numeric_limits<uint16_t>::max()) {
            throw std::runtime_error("Map.wz rare side-table exceeded uint16");
          }
          it->second = static_cast<uint16_t>(data.rare.size());
          data.rare.push_back(rare);
        }
        field.rare_index_ = it->second;
      }

      const uint64_t mr_bits = std::bit_cast<uint64_t>(meta.mob_rate);
      if (mr_bits != 0U) {
        const auto [it, inserted] =
            mob_rate_intern.try_emplace(mr_bits, uint16_t{0});
        if (inserted) {
          if (data.mob_rates.size() > std::numeric_limits<uint16_t>::max()) {
            throw std::runtime_error("Map.wz mobRate table exceeded uint16");
          }
          it->second = static_cast<uint16_t>(data.mob_rates.size());
          data.mob_rates.push_back(meta.mob_rate);
        }
        field.mob_rate_index_ = it->second;
      }

      if (meta.field_limit != 0) {
        const auto [it, inserted] =
            field_limit_intern.try_emplace(meta.field_limit, uint16_t{0});
        if (inserted) {
          if (data.field_limits.size() > std::numeric_limits<uint16_t>::max()) {
            throw std::runtime_error(
                "Map.wz fieldLimit table exceeded uint16");
          }
          it->second = static_cast<uint16_t>(data.field_limits.size());
          data.field_limits.push_back(meta.field_limit);
        }
        field.field_limit_index_ = it->second;
      }

      field.bgm_index_ = intern_str(meta.str_offsets[kStrBgm]);
      field.map_mark_index_ = intern_str(meta.str_offsets[kStrMapMark]);
      field.on_user_enter_index_ =
          intern_str(meta.str_offsets[kStrOnUserEnter]);
      field.on_first_user_enter_index_ =
          intern_str(meta.str_offsets[kStrOnFirstUserEnter]);
      field.field_script_index_ =
          intern_str(meta.str_offsets[kStrFieldScript]);

      for (uint8_t s = 0; s < kSectionCount; ++s) {
        if (meta.ranges[s].present) {
          meta.ranges[s].offset += sec_base[s];
        }
      }
      if (meta.fh.bin_count != 0) {
        meta.fh.bin_base += bin_off_base;
      }
      info.field_ids_.push_back(field.field_id_);
      info.fields_.push_back(field);
      own_meta.push_back(meta);
    }

    chunk = ParseChunk{};
  }

  constexpr uint16_t kUnassignedGeom = std::numeric_limits<uint16_t>::max();
  std::vector<uint16_t> own_geom_index(info.fields_.size(), kUnassignedGeom);
  const auto intern_geometry = [&](const SectionRanges& ranges,
                                   const FootholdMeta& fh,
                                   const int16_t sp_index) -> uint16_t {
    const uint16_t fh_count = ranges[kFoothold].count;
    const uint16_t lr_count = ranges[kLadderRope].count;
    const uint16_t portal_count = ranges[kPortal].count;
    const uint16_t life_count = ranges[kLife].count;
    const uint16_t reactor_count = ranges[kReactor].count;
    const uint16_t area_count = ranges[kArea].count;
    const uint16_t seat_count = ranges[kSeat].count;
    if (fh_count == 0 && lr_count == 0 && portal_count == 0 &&
        life_count == 0 && reactor_count == 0 && area_count == 0 &&
        seat_count == 0 && fh.bin_count == 0 && fh.left == 0 && fh.top == 0 &&
        fh.right == 0 && fh.bottom == 0 && sp_index == -1) {
      return 0;
    }
    if (data.geometries.size() >= kUnassignedGeom) {
      throw std::runtime_error("Map.wz geometry side-table exceeded uint16");
    }
    const auto idx = static_cast<uint16_t>(data.geometries.size());
    data.geometries.push_back(detail::FieldGeometry{
        .foothold_offset = fh_count == 0 ? 0U : ranges[kFoothold].offset,
        .ladder_rope_offset = lr_count == 0 ? 0U : ranges[kLadderRope].offset,
        .portal_offset = portal_count == 0 ? 0U : ranges[kPortal].offset,
        .life_offset = life_count == 0 ? 0U : ranges[kLife].offset,
        .reactor_offset = reactor_count == 0 ? 0U : ranges[kReactor].offset,
        .area_offset = area_count == 0 ? 0U : ranges[kArea].offset,
        .seat_offset = seat_count == 0 ? 0U : ranges[kSeat].offset,
        .fh_bin_base = fh.bin_base,
        .foothold_count = fh_count,
        .ladder_rope_count = lr_count,
        .portal_count = portal_count,
        .life_count = life_count,
        .reactor_count = reactor_count,
        .area_count = area_count,
        .seat_count = seat_count,
        .fh_bin_count = fh.bin_count,
        .fh_left = fh.left,
        .fh_top = fh.top,
        .fh_right = fh.right,
        .fh_bottom = fh.bottom,
        .sp_portal_index = sp_index,
    });
    return idx;
  };
  const auto ensure_own_geometry = [&](const size_t index) -> uint16_t {
    uint16_t& slot = own_geom_index[index];
    if (slot == kUnassignedGeom) {
      const OwnMapMeta& own = own_meta[index];
      slot = intern_geometry(own.ranges, own.fh, own.sp_portal_index);
    }
    return slot;
  };

  constexpr uint32_t kDenseSnsMask =
      uint32_t{1}
      << std::to_underlying(FieldTemplate::FlagBit::kDenseFootholdSns);

  for (size_t i = 0; i < info.fields_.size(); ++i) {
    FieldTemplate& field = info.fields_[i];
    if (field.link_ != 0) {
      continue;
    }
    field.geom_index_ = ensure_own_geometry(i);
    if (own_meta[i].fh.dense_sns) {
      field.flags_ |= kDenseSnsMask;
    }
  }

  for (size_t i = 0; i < info.fields_.size(); ++i) {
    FieldTemplate& field = info.fields_[i];
    if (field.link_ == 0) {
      continue;
    }
    const auto target_it =
        std::ranges::lower_bound(info.field_ids_, field.link_);
    if (target_it == info.field_ids_.end() || *target_it != field.link_) {
      throw std::runtime_error(
          std::format("Map.wz field {} links to missing field {}",
                      field.field_id_, field.link_));
    }
    const auto target_index =
        static_cast<size_t>(target_it - info.field_ids_.begin());
    const OwnMapMeta& own = own_meta[i];
    const OwnMapMeta& target_own = own_meta[target_index];

    bool any_own_present = false;
    for (uint8_t section = 0; section < kSectionCount; ++section) {
      if (own.ranges[section].present) {
        any_own_present = true;
        break;
      }
    }

    if (!any_own_present) {
      field.geom_index_ = ensure_own_geometry(target_index);
      if (target_own.fh.dense_sns) {
        field.flags_ |= kDenseSnsMask;
      }
    } else {
      SectionRanges ranges = own.ranges;
      for (uint8_t section = 0; section < kSectionCount; ++section) {
        if (!ranges[section].present) {
          ranges[section] = target_own.ranges[section];
        }
      }
      const FootholdMeta& fh_meta =
          own.ranges[kFoothold].present ? own.fh : target_own.fh;
      const int16_t sp_index = own.ranges[kPortal].present
                                   ? own.sp_portal_index
                                   : target_own.sp_portal_index;
      field.geom_index_ = intern_geometry(ranges, fh_meta, sp_index);
      if (fh_meta.dense_sns) {
        field.flags_ |= kDenseSnsMask;
      }
    }
    ++info.stats_.linked_fields;
  }

  info.fields_.shrink_to_fit();
  info.field_ids_.shrink_to_fit();
  data.footholds.shrink_to_fit();
  data.ladder_ropes.shrink_to_fit();
  data.portals.shrink_to_fit();
  data.lives.shrink_to_fit();
  data.reactors.shrink_to_fit();
  data.areas.shrink_to_fit();
  data.seats.shrink_to_fit();
  data.rare.shrink_to_fit();
  data.geometries.shrink_to_fit();
  data.mob_rates.shrink_to_fit();
  data.field_limits.shrink_to_fit();
  data.str_offsets.shrink_to_fit();
  data.fh_bin_offsets.shrink_to_fit();
  data.fh_bin_indices.shrink_to_fit();

  info.stats_.fields = info.fields_.size();
  info.stats_.footholds = data.footholds.size();
  info.stats_.ladder_ropes = data.ladder_ropes.size();
  info.stats_.portals = data.portals.size();
  info.stats_.lives = data.lives.size();
  info.stats_.reactors = data.reactors.size();
  info.stats_.areas = data.areas.size();
  info.stats_.seats = data.seats.size();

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

const FieldInfo& FieldInfo::Get() { return GameData::Get().field_info(); }

}  // namespace lonems::wz
