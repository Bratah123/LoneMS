#ifndef LONEMS_WZ_FIELD_INFO_H_
#define LONEMS_WZ_FIELD_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#define LONEMS_FIELD_INFO_INTS(F)                  \
  F(version, "version")                            \
  F(town, "town")                                  \
  F(swim, "swim")                                  \
  F(fly, "fly")                                    \
  F(cloud, "cloud")                                \
  F(return_map, "returnMap")                       \
  F(forced_return, "forcedReturn")                 \
  F(field_limit, "fieldLimit")                     \
  F(field_type, "fieldType")                       \
  F(field_sub_type, "fieldSubType")                \
  F(link, "link")                                  \
  F(hide_minimap, "hideMinimap")                   \
  F(no_map_cmd, "noMapCmd")                        \
  F(personal_shop, "personalShop")                 \
  F(entrusted_shop, "entrustedShop")               \
  F(everlast, "everlast")                          \
  F(party_only, "partyOnly")                       \
  F(expedition_only, "expeditionOnly")             \
  F(reactor_shuffle, "reactorShuffle")             \
  F(dec_hp, "decHP")                               \
  F(dec_hp_r, "decHPr")                            \
  F(dec_mp, "decMP")                               \
  F(dec_interval, "decInterval")                   \
  F(dec_rate, "decRate")                           \
  F(inc_interval, "incInterval")                   \
  F(inc_mp_r, "incMPr")                            \
  F(protect_item, "protectItem")                   \
  F(protect_set_key, "protectSetKey")              \
  F(time_limit, "timeLimit")                       \
  F(time_left, "timeLeft")                         \
  F(timeout, "timeout")                            \
  F(lv_limit, "lvLimit")                           \
  F(lv_force_move, "lvForceMove")                  \
  F(consume_item_cool_time, "consumeItemCoolTime") \
  F(party_bonus_r, "partyBonusR")                  \
  F(fixed_mob_capacity, "fixedMobCapacity")        \
  F(create_mob_interval, "createMobInterval")      \
  F(drop_expire, "dropExpire")                     \
  F(move_limit, "moveLimit")                       \
  F(no_chair, "noChair")                           \
  F(vr_top, "VRTop")                               \
  F(vr_left, "VRLeft")                             \
  F(vr_bottom, "VRBottom")                         \
  F(vr_right, "VRRight")                           \
  F(lb_top, "LBTop")                               \
  F(lb_side, "LBSide")                             \
  F(lb_bottom, "LBBottom")                         \
  F(quarter_view, "quarterView")                   \
  F(stand_alone, "standAlone")                     \
  F(party_stand_alone, "partyStandAlone")          \
  F(revive_cur_field, "reviveCurField")            \
  F(death_count, "deathCount")                     \
  F(barrier, "barrier")                            \
  F(need_skill_for_fly, "needSkillForFly")         \
  F(force_speed, "forceSpeed")                     \
  F(force_jump, "forceJump")                       \
  F(limit_speed_and_jump, "limitSpeedAndJump")     \
  F(soul_field_type, "soulFieldType")              \
  F(riding_field, "ridingField")                   \
  F(login_return, "loginReturn")                   \
  F(large_split, "largeSplit")                     \
  F(no_regen_map, "noRegenMap")

#define LONEMS_FIELD_INFO_DOUBLES(F) \
  F(mob_rate, "mobRate")             \
  F(recovery, "recovery")            \
  F(fs, "fs")

#define LONEMS_FIELD_INFO_STRINGS(F)         \
  F(bgm, "bgm")                              \
  F(map_mark, "mapMark")                     \
  F(on_user_enter, "onUserEnter")            \
  F(on_first_user_enter, "onFirstUserEnter") \
  F(field_script, "fieldScript")             \
  F(map_name, "mapName")                     \
  F(street_name, "streetName")               \
  F(map_desc, "mapDesc")                     \
  F(effect, "effect")

// Compact 8-byte string view over a WzPackage interned string (whose 4-byte LE
// byte length sits immediately before data_). Empty strings store nullptr.
class WzStringView {
 public:
  constexpr WzStringView() = default;

  [[nodiscard]] static WzStringView FromPackageString(
      const std::string_view text) noexcept {
    return WzStringView(text.empty() ? nullptr : text.data());
  }

  [[nodiscard]] std::string_view view() const noexcept {
    if (data_ == nullptr) {
      return {};
    }
    const auto* raw = reinterpret_cast<const uint8_t*>(data_ - 4);
    const uint32_t length = static_cast<uint32_t>(raw[0]) |
                            (static_cast<uint32_t>(raw[1]) << 8) |
                            (static_cast<uint32_t>(raw[2]) << 16) |
                            (static_cast<uint32_t>(raw[3]) << 24);
    return {data_, length};
  }

  // NOLINTNEXTLINE(google-explicit-constructor,cppcoreguidelines-explicit-constructor,misc-explicit-constructor)
  [[nodiscard]] operator std::string_view() const noexcept { return view(); }
  [[nodiscard]] bool empty() const noexcept { return data_ == nullptr; }
  [[nodiscard]] size_t size() const noexcept { return view().size(); }
  [[nodiscard]] const char* data() const noexcept { return view().data(); }

  [[nodiscard]] friend bool operator==(const WzStringView lhs,
                                       const std::string_view rhs) noexcept {
    return lhs.view() == rhs;
  }
  [[nodiscard]] friend bool operator==(const WzStringView lhs,
                                       const WzStringView rhs) noexcept {
    return lhs.view() == rhs.view();
  }

 private:
  explicit constexpr WzStringView(const char* data) noexcept : data_(data) {}
  const char* data_ = nullptr;
};

// Map.wz foothold/<page>/<zmass>/<sn>: page is the layer, zmass the group
struct StaticFoothold {
  int16_t sn = 0;
  int16_t zmass = 0;
  int16_t prev = 0;
  int16_t next = 0;
  int16_t x1 = 0;
  int16_t y1 = 0;
  int16_t x2 = 0;
  int16_t y2 = 0;
  int16_t piece = 0;
  int16_t force = 0;
  int16_t drag = 0;
  uint8_t page = 0;
  bool cant_through : 1 = false;
  bool forbid_fall_down : 1 = false;
};

struct LadderOrRope {
  int16_t sn = 0;
  int16_t x = 0;
  int16_t y1 = 0;
  int16_t y2 = 0;
  int16_t piece = 0;
  uint8_t page = 0;
  bool ladder : 1 = false;
  bool upper_foothold : 1 = false;
  bool hide_eu : 1 = false;
  bool mouse_only_eu : 1 = false;
};

struct Portal {
  WzStringView name;
  WzStringView target_name;
  WzStringView script;
  int32_t target_field = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t h_range = 0;
  int16_t v_range = 0;
  int16_t sn = 0;
  uint8_t type = 0;
  bool hide_tooltip : 1 = false;
  bool only_once : 1 = false;
  bool enchant_portal : 1 = false;
  bool shown_at_minimap : 1 = false;
  bool teleport : 1 = false;
};

enum class LifeType : uint8_t { kMob, kNpc };

// One Map.wz life/<n> spawn point
struct FieldLife {
  WzStringView limited_name;
  int32_t id = 0;
  int32_t mob_time = 0;
  int32_t mob_alive_req = 0;
  int32_t regen_start = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t cy = 0;
  int16_t fh = 0;
  int16_t rx0 = 0;
  int16_t rx1 = 0;
  LifeType type = LifeType::kMob;
  bool flip : 1 = false;
  bool hide : 1 = false;
  bool mob_time_on_die : 1 = false;
  bool use_day : 1 = false;
  bool use_night : 1 = false;
  bool dummy : 1 = false;
};

// One Map.wz reactor/<n> placement
struct FieldReactor {
  WzStringView name;
  int32_t id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t reactor_time = 0;
  bool flip = false;
  bool phantom_forest = false;
};

struct AreaInfo {
  WzStringView name;
  WzStringView team;
  int16_t x1 = 0;
  int16_t y1 = 0;
  int16_t x2 = 0;
  int16_t y2 = 0;
};

struct FieldSeat {
  int32_t sn = 0;
  WzVector position;
};

namespace detail {

struct RareFieldInfo {
  double recovery = 0.0;
  double fs = 0.0;
  int32_t field_sub_type = 0;
  int32_t dec_hp = 0;
  int32_t dec_hp_r = 0;
  int32_t dec_mp = 0;
  int32_t dec_interval = 0;
  int32_t dec_rate = 0;
  int32_t inc_interval = 0;
  int32_t inc_mp_r = 0;
  int32_t protect_item = 0;
  int32_t protect_set_key = 0;
  int32_t time_limit = 0;
  int32_t time_left = 0;
  int32_t timeout = 0;
  int32_t lv_limit = 0;
  int32_t lv_force_move = 0;
  int32_t consume_item_cool_time = 0;
  int32_t party_bonus_r = 0;
  int32_t fixed_mob_capacity = 0;
  int32_t create_mob_interval = 0;
  int32_t drop_expire = 0;
  int32_t move_limit = 0;
  int32_t lb_top = 0;
  int32_t lb_side = 0;
  int32_t lb_bottom = 0;
  int32_t death_count = 0;
  int32_t barrier = 0;
  int32_t force_speed = 0;
  int32_t force_jump = 0;
  int32_t soul_field_type = 0;
  int32_t riding_field = 0;
  int32_t login_return = 0;
  int32_t large_split = 0;
  uint32_t map_name_offset = 0;
  uint32_t street_name_offset = 0;
  uint32_t map_desc_offset = 0;
  uint32_t effect_offset = 0;
};

struct FieldGeometry {
  uint32_t foothold_offset = 0;
  uint32_t ladder_rope_offset = 0;
  uint32_t portal_offset = 0;
  uint32_t life_offset = 0;
  uint32_t reactor_offset = 0;
  uint32_t area_offset = 0;
  uint32_t seat_offset = 0;
  uint32_t fh_bin_base = 0;

  uint16_t foothold_count = 0;
  uint16_t ladder_rope_count = 0;
  uint16_t portal_count = 0;
  uint16_t life_count = 0;
  uint16_t reactor_count = 0;
  uint16_t area_count = 0;
  uint16_t seat_count = 0;
  uint16_t fh_bin_count = 0;

  int16_t fh_left = 0;
  int16_t fh_top = 0;
  int16_t fh_right = 0;
  int16_t fh_bottom = 0;
  int16_t sp_portal_index = -1;
};

struct FieldInfoData {
  const WzPackage* package = nullptr;
  std::vector<StaticFoothold> footholds;
  std::vector<LadderOrRope> ladder_ropes;
  std::vector<Portal> portals;
  std::vector<FieldLife> lives;
  std::vector<FieldReactor> reactors;
  std::vector<AreaInfo> areas;
  std::vector<FieldSeat> seats;
  std::vector<RareFieldInfo> rare;
  std::vector<FieldGeometry> geometries;
  std::vector<double> mob_rates;
  std::vector<int32_t> field_limits;
  std::vector<uint32_t> str_offsets;
  // Compact uniform X-binned CSR foothold index over non-vertical footholds.
  // For a map with fh_bin_count > 0, offsets[fh_bin_base .. +fh_bin_count]
  // slices fh_bin_indices (template-local foothold indices in strictly
  // ascending order).
  std::vector<uint32_t> fh_bin_offsets;
  std::vector<uint16_t> fh_bin_indices;
};

}  // namespace detail

class FieldTemplate {
 public:
  static constexpr uint32_t kFootholdBinShift = 7;  // 128px X columns

  [[nodiscard]] int32_t field_id() const noexcept { return field_id_; }

  [[nodiscard]] int32_t version() const noexcept {
    return static_cast<int32_t>(static_cast<int8_t>(flags_ >> kVersionShift));
  }
  [[nodiscard]] int32_t town() const noexcept { return Flag(FlagBit::kTown); }
  [[nodiscard]] int32_t swim() const noexcept { return Flag(FlagBit::kSwim); }
  [[nodiscard]] int32_t fly() const noexcept { return Flag(FlagBit::kFly); }
  [[nodiscard]] int32_t cloud() const noexcept { return Flag(FlagBit::kCloud); }
  [[nodiscard]] int32_t return_map() const noexcept { return return_map_; }
  [[nodiscard]] int32_t forced_return() const noexcept {
    return forced_return_;
  }
  [[nodiscard]] int32_t field_limit() const noexcept {
    return data_ != nullptr ? data_->field_limits[field_limit_index_] : 0;
  }
  [[nodiscard]] int32_t field_type() const noexcept { return field_type_; }
  [[nodiscard]] int32_t field_sub_type() const noexcept {
    return Rare().field_sub_type;
  }
  [[nodiscard]] int32_t link() const noexcept { return link_; }
  [[nodiscard]] int32_t hide_minimap() const noexcept {
    return Flag(FlagBit::kHideMinimap);
  }
  [[nodiscard]] int32_t no_map_cmd() const noexcept {
    return Flag(FlagBit::kNoMapCmd);
  }
  [[nodiscard]] int32_t personal_shop() const noexcept {
    return Flag(FlagBit::kPersonalShop);
  }
  [[nodiscard]] int32_t entrusted_shop() const noexcept {
    return Flag(FlagBit::kEntrustedShop);
  }
  [[nodiscard]] int32_t everlast() const noexcept {
    return Flag(FlagBit::kEverlast);
  }
  [[nodiscard]] int32_t party_only() const noexcept {
    return Flag(FlagBit::kPartyOnly);
  }
  [[nodiscard]] int32_t expedition_only() const noexcept {
    return Flag(FlagBit::kExpeditionOnly);
  }
  [[nodiscard]] int32_t reactor_shuffle() const noexcept {
    return Flag(FlagBit::kReactorShuffle);
  }
  [[nodiscard]] int32_t dec_hp() const noexcept { return Rare().dec_hp; }
  [[nodiscard]] int32_t dec_hp_r() const noexcept { return Rare().dec_hp_r; }
  [[nodiscard]] int32_t dec_mp() const noexcept { return Rare().dec_mp; }
  [[nodiscard]] int32_t dec_interval() const noexcept {
    return Rare().dec_interval;
  }
  [[nodiscard]] int32_t dec_rate() const noexcept { return Rare().dec_rate; }
  [[nodiscard]] int32_t inc_interval() const noexcept {
    return Rare().inc_interval;
  }
  [[nodiscard]] int32_t inc_mp_r() const noexcept { return Rare().inc_mp_r; }
  [[nodiscard]] int32_t protect_item() const noexcept {
    return Rare().protect_item;
  }
  [[nodiscard]] int32_t protect_set_key() const noexcept {
    return Rare().protect_set_key;
  }
  [[nodiscard]] int32_t time_limit() const noexcept {
    return Rare().time_limit;
  }
  [[nodiscard]] int32_t time_left() const noexcept { return Rare().time_left; }
  [[nodiscard]] int32_t timeout() const noexcept { return Rare().timeout; }
  [[nodiscard]] int32_t lv_limit() const noexcept { return Rare().lv_limit; }
  [[nodiscard]] int32_t lv_force_move() const noexcept {
    return Rare().lv_force_move;
  }
  [[nodiscard]] int32_t consume_item_cool_time() const noexcept {
    return Rare().consume_item_cool_time;
  }
  [[nodiscard]] int32_t party_bonus_r() const noexcept {
    return Rare().party_bonus_r;
  }
  [[nodiscard]] int32_t fixed_mob_capacity() const noexcept {
    return Rare().fixed_mob_capacity;
  }
  [[nodiscard]] int32_t create_mob_interval() const noexcept {
    return Rare().create_mob_interval;
  }
  [[nodiscard]] int32_t drop_expire() const noexcept {
    return Rare().drop_expire;
  }
  [[nodiscard]] int32_t move_limit() const noexcept {
    return Rare().move_limit;
  }
  [[nodiscard]] int32_t no_chair() const noexcept {
    return Flag(FlagBit::kNoChair);
  }
  [[nodiscard]] int32_t vr_top() const noexcept { return vr_top_; }
  [[nodiscard]] int32_t vr_left() const noexcept { return vr_left_; }
  [[nodiscard]] int32_t vr_bottom() const noexcept { return vr_bottom_; }
  [[nodiscard]] int32_t vr_right() const noexcept { return vr_right_; }
  [[nodiscard]] int32_t lb_top() const noexcept { return Rare().lb_top; }
  [[nodiscard]] int32_t lb_side() const noexcept { return Rare().lb_side; }
  [[nodiscard]] int32_t lb_bottom() const noexcept { return Rare().lb_bottom; }
  [[nodiscard]] int32_t quarter_view() const noexcept {
    return Flag(FlagBit::kQuarterView);
  }
  [[nodiscard]] int32_t stand_alone() const noexcept {
    return Flag(FlagBit::kStandAlone);
  }
  [[nodiscard]] int32_t party_stand_alone() const noexcept {
    return Flag(FlagBit::kPartyStandAlone);
  }
  [[nodiscard]] int32_t revive_cur_field() const noexcept {
    return Flag(FlagBit::kReviveCurField);
  }
  [[nodiscard]] int32_t death_count() const noexcept {
    return Rare().death_count;
  }
  [[nodiscard]] int32_t barrier() const noexcept { return Rare().barrier; }
  [[nodiscard]] int32_t need_skill_for_fly() const noexcept {
    return Flag(FlagBit::kNeedSkillForFly);
  }
  [[nodiscard]] int32_t force_speed() const noexcept {
    return Rare().force_speed;
  }
  [[nodiscard]] int32_t force_jump() const noexcept {
    return Rare().force_jump;
  }
  [[nodiscard]] int32_t limit_speed_and_jump() const noexcept {
    return Flag(FlagBit::kLimitSpeedAndJump);
  }
  [[nodiscard]] int32_t soul_field_type() const noexcept {
    return Rare().soul_field_type;
  }
  [[nodiscard]] int32_t riding_field() const noexcept {
    return Rare().riding_field;
  }
  [[nodiscard]] int32_t login_return() const noexcept {
    return Rare().login_return;
  }
  [[nodiscard]] int32_t large_split() const noexcept {
    return Rare().large_split;
  }
  [[nodiscard]] int32_t no_regen_map() const noexcept {
    return Flag(FlagBit::kNoRegenMap);
  }

  [[nodiscard]] double mob_rate() const noexcept {
    return data_ != nullptr ? data_->mob_rates[mob_rate_index_] : 0.0;
  }
  [[nodiscard]] double recovery() const noexcept { return Rare().recovery; }
  [[nodiscard]] bool has_recovery() const noexcept {
    return Flag(FlagBit::kHasRecovery) != 0;
  }
  [[nodiscard]] double fs() const noexcept { return Rare().fs; }

  [[nodiscard]] std::string_view bgm() const noexcept {
    return ResolveStringIndex(bgm_index_);
  }
  [[nodiscard]] std::string_view map_mark() const noexcept {
    return ResolveStringIndex(map_mark_index_);
  }
  [[nodiscard]] std::string_view on_user_enter() const noexcept {
    return ResolveStringIndex(on_user_enter_index_);
  }
  [[nodiscard]] std::string_view on_first_user_enter() const noexcept {
    return ResolveStringIndex(on_first_user_enter_index_);
  }
  [[nodiscard]] std::string_view field_script() const noexcept {
    return ResolveStringIndex(field_script_index_);
  }
  [[nodiscard]] std::string_view map_name() const noexcept {
    return ResolveString(Rare().map_name_offset);
  }
  [[nodiscard]] std::string_view street_name() const noexcept {
    return ResolveString(Rare().street_name_offset);
  }
  [[nodiscard]] std::string_view map_desc() const noexcept {
    return ResolveString(Rare().map_desc_offset);
  }
  [[nodiscard]] std::string_view effect() const noexcept {
    return ResolveString(Rare().effect_offset);
  }

  // Sorted by sn
  [[nodiscard]] std::span<const StaticFoothold> footholds() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.foothold_count == 0
               ? std::span<const StaticFoothold>{}
               : std::span<const StaticFoothold>{
                     data_->footholds.data() + g.foothold_offset,
                     g.foothold_count};
  }
  [[nodiscard]] std::span<const LadderOrRope> ladder_ropes() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.ladder_rope_count == 0
               ? std::span<const LadderOrRope>{}
               : std::span<const LadderOrRope>{
                     data_->ladder_ropes.data() + g.ladder_rope_offset,
                     g.ladder_rope_count};
  }
  [[nodiscard]] std::span<const Portal> portals() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.portal_count == 0
               ? std::span<const Portal>{}
               : std::span<const Portal>{
                     data_->portals.data() + g.portal_offset, g.portal_count};
  }
  [[nodiscard]] std::span<const FieldLife> lives() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.life_count == 0
               ? std::span<const FieldLife>{}
               : std::span<const FieldLife>{data_->lives.data() + g.life_offset,
                                            g.life_count};
  }
  [[nodiscard]] std::span<const FieldReactor> reactors() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.reactor_count == 0
               ? std::span<const FieldReactor>{}
               : std::span<const FieldReactor>{
                     data_->reactors.data() + g.reactor_offset,
                     g.reactor_count};
  }
  [[nodiscard]] std::span<const AreaInfo> areas() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.area_count == 0
               ? std::span<const AreaInfo>{}
               : std::span<const AreaInfo>{data_->areas.data() + g.area_offset,
                                           g.area_count};
  }
  [[nodiscard]] std::span<const FieldSeat> seats() const noexcept {
    const detail::FieldGeometry& g = Geom();
    return g.seat_count == 0
               ? std::span<const FieldSeat>{}
               : std::span<const FieldSeat>{data_->seats.data() + g.seat_offset,
                                            g.seat_count};
  }

  // Cached foothold bounding box across all footholds of the map (0 if none)
  [[nodiscard]] bool has_footholds() const noexcept {
    return Geom().foothold_count != 0;
  }
  [[nodiscard]] int32_t foothold_left() const noexcept {
    return Geom().fh_left;
  }
  [[nodiscard]] int32_t foothold_top() const noexcept { return Geom().fh_top; }
  [[nodiscard]] int32_t foothold_right() const noexcept {
    return Geom().fh_right;
  }
  [[nodiscard]] int32_t foothold_bottom() const noexcept {
    return Geom().fh_bottom;
  }

  // Candidate foothold indices (into footholds(), strictly ascending) whose X
  // span intersects the 128px column holding x. Vertical footholds are omitted.
  [[nodiscard]] std::span<const uint16_t> FootholdCandidatesAtX(
      const int32_t x) const noexcept {
    const detail::FieldGeometry& g = Geom();
    if (g.fh_bin_count == 0 || x < g.fh_left || x > g.fh_right) {
      return {};
    }
    const auto bin = static_cast<uint32_t>(
        static_cast<uint64_t>(int64_t{x} - g.fh_left) >> kFootholdBinShift);
    const uint32_t* const offsets =
        data_->fh_bin_offsets.data() + g.fh_bin_base + bin;
    return {data_->fh_bin_indices.data() + offsets[0], offsets[1] - offsets[0]};
  }

  [[nodiscard]] const StaticFoothold* GetFoothold(
      const int32_t sn) const noexcept {
    const detail::FieldGeometry& g = Geom();
    if (g.foothold_count == 0) {
      return nullptr;
    }
    if (Flag(FlagBit::kDenseFootholdSns) != 0) {
      const StaticFoothold* const fhs =
          data_->footholds.data() + g.foothold_offset;
      const auto delta = static_cast<uint64_t>(int64_t{sn} - fhs[0].sn);
      if (delta < g.foothold_count) {
        return &fhs[static_cast<size_t>(delta)];
      }
      return nullptr;
    }
    return FindFootholdSlow(sn);
  }
  [[nodiscard]] const Portal* GetPortalByName(
      const std::string_view name) const noexcept {
    if (name == "sp") {
      const detail::FieldGeometry& g = Geom();
      return g.sp_portal_index >= 0
                 ? &data_->portals[g.portal_offset +
                                   static_cast<uint32_t>(g.sp_portal_index)]
                 : nullptr;
    }
    return FindPortalByNameSlow(name);
  }

 private:
  friend class FieldInfo;

  static constexpr uint32_t kVersionShift = 24;

  enum class FlagBit : uint8_t {
    kTown = 0,
    kSwim,
    kFly,
    kCloud,
    kHideMinimap,
    kNoMapCmd,
    kPersonalShop,
    kEntrustedShop,
    kEverlast,
    kPartyOnly,
    kExpeditionOnly,
    kReactorShuffle,
    kNoChair,
    kQuarterView,
    kStandAlone,
    kPartyStandAlone,
    kReviveCurField,
    kNeedSkillForFly,
    kLimitSpeedAndJump,
    kNoRegenMap,
    kHasRecovery,
    kDenseFootholdSns,
  };
  static_assert(std::to_underlying(FlagBit::kDenseFootholdSns) < kVersionShift);

  [[nodiscard]] int32_t Flag(const FlagBit bit) const noexcept {
    return static_cast<int32_t>((flags_ >> std::to_underlying(bit)) & 1U);
  }

  [[nodiscard]] const StaticFoothold* FindFootholdSlow(
      int32_t sn) const noexcept;
  [[nodiscard]] const Portal* FindPortalByNameSlow(
      std::string_view name) const noexcept;

  [[nodiscard]] std::string_view ResolveString(
      const uint32_t offset) const noexcept {
    return offset == 0 ? std::string_view{} : data_->package->string(offset);
  }

  [[nodiscard]] std::string_view ResolveStringIndex(
      const uint16_t index) const noexcept {
    return index == 0 ? std::string_view{}
                      : data_->package->string(data_->str_offsets[index]);
  }

  [[nodiscard]] const detail::RareFieldInfo& Rare() const noexcept {
    static constexpr detail::RareFieldInfo kDefault{};
    return data_ != nullptr ? data_->rare[rare_index_] : kDefault;
  }

  [[nodiscard]] const detail::FieldGeometry& Geom() const noexcept {
    static constexpr detail::FieldGeometry kDefault{};
    return data_ != nullptr ? data_->geometries[geom_index_] : kDefault;
  }

  const detail::FieldInfoData* data_ = nullptr;

  int32_t field_id_ = 0;
  int32_t return_map_ = 0;
  int32_t forced_return_ = 0;
  int32_t link_ = 0;
  uint32_t flags_ = 0;

  int16_t vr_top_ = 0;
  int16_t vr_left_ = 0;
  int16_t vr_bottom_ = 0;
  int16_t vr_right_ = 0;
  int16_t field_type_ = 0;
  uint16_t mob_rate_index_ = 0;
  uint16_t field_limit_index_ = 0;
  uint16_t bgm_index_ = 0;
  uint16_t map_mark_index_ = 0;
  uint16_t on_user_enter_index_ = 0;
  uint16_t on_first_user_enter_index_ = 0;
  uint16_t field_script_index_ = 0;
  uint16_t rare_index_ = 0;
  uint16_t geom_index_ = 0;
};

struct FieldInfoStats {
  size_t fields = 0;
  size_t linked_fields = 0;
  size_t footholds = 0;
  size_t ladder_ropes = 0;
  size_t portals = 0;
  size_t lives = 0;
  size_t reactors = 0;
  size_t areas = 0;
  size_t seats = 0;
};

// Every Map.wz/Map/Map<n>/<id>.img. Strings view the package's mapped cache,
// so the package must outlive this
class FieldInfo {
 public:
  [[nodiscard]] static FieldInfo Load(const WzPackage& map_wz);
  [[nodiscard]] static const FieldInfo& Get();

  FieldInfo(const FieldInfo&) = delete;
  FieldInfo& operator=(const FieldInfo&) = delete;
  FieldInfo(FieldInfo&&) noexcept = default;
  FieldInfo& operator=(FieldInfo&&) noexcept = default;
  ~FieldInfo() = default;

  [[nodiscard]] const FieldTemplate* GetField(
      const int32_t field_id) const noexcept {
    size_t len = field_ids_.size();
    if (len == 0) {
      return nullptr;
    }
    const int32_t* base = field_ids_.data();
    while (len > 1) {
      const size_t half = len >> 1;
      base += (base[half] <= field_id) ? half : 0;
      len -= half;
    }
    return *base == field_id
               ? &fields_[static_cast<size_t>(base - field_ids_.data())]
               : nullptr;
  }
  [[nodiscard]] std::span<const FieldTemplate> fields() const {
    return fields_;
  }
  [[nodiscard]] const FieldInfoStats& stats() const { return stats_; }
  // True for a field a Map.wz WorldMap spot lists under mapNo
  [[nodiscard]] bool IsWorldMapField(int32_t field_id) const;

 private:
  FieldInfo() = default;

  static void LoadInfo(FieldTemplate& field, detail::RareFieldInfo& rare,
                       bool& has_rare, double& mob_rate, int32_t& field_limit,
                       std::array<uint32_t, 5>& str_offsets, WzProperty info,
                       const char* string_base);

  std::vector<int32_t> field_ids_;
  std::vector<FieldTemplate> fields_;
  std::vector<int32_t> world_map_fields_;
  std::unique_ptr<detail::FieldInfoData> data_;
  FieldInfoStats stats_;
};

}  // namespace lonems::wz

template <>
struct std::formatter<lonems::wz::WzStringView>
    : std::formatter<std::string_view> {
  auto format(const lonems::wz::WzStringView value,
              std::format_context& ctx) const {
    return std::formatter<std::string_view>::format(value.view(), ctx);
  }
};

#endif  // LONEMS_WZ_FIELD_INFO_H_
