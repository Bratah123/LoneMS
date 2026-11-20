#ifndef LONEMS_WZ_FIELD_INFO_H_
#define LONEMS_WZ_FIELD_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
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
  F(max_death_count, "maxDeathCount")              \
  F(barrier, "barrier")                            \
  F(need_skill_for_fly, "needSkillForFly")         \
  F(force_speed, "forceSpeed")                     \
  F(force_jump, "forceJump")                       \
  F(limit_speed_and_jump, "limitSpeedAndJump")     \
  F(soul_field_type, "soulFieldType")              \
  F(riding_field, "ridingField")                   \
  F(login_return, "loginReturn")                   \
  F(large_split, "largeSplit")                     \
  F(no_regen_map, "noRegenMap")                    \
  F(no_follow_character, "nofollowCharacter")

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

// Map.wz foothold/<page>/<zmass>/<sn>: page is the layer, zmass the group
struct StaticFoothold {
  int16_t sn = 0;
  int16_t page = 0;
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
  bool cant_through = false;
  bool forbid_fall_down = false;
};

struct LadderOrRope {
  int32_t sn = 0;
  int32_t x = 0;
  int32_t y1 = 0;
  int32_t y2 = 0;
  int32_t page = 0;
  int32_t piece = 0;
  bool ladder = false;
  bool upper_foothold = false;
  bool hide_eu = false;
  bool mouse_only_eu = false;
};

struct Portal {
  int32_t sn = 0;
  std::string_view name;
  int32_t type = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t target_field = 0;
  std::string_view target_name;
  std::string_view script;
  std::string_view image;
  std::string_view reactor_name;
  std::string_view session_value;
  std::string_view session_value_key;
  std::string_view team_start_point;
  int32_t delay = 0;
  int32_t horizontal_impact = 0;
  int32_t vertical_impact = 0;
  int32_t h_range = 0;
  int32_t v_range = 0;
  bool hide_tooltip = false;
  bool only_once = false;
  bool enchant_portal = false;
  bool shown_at_minimap = false;
  bool teleport = false;
};

enum class LifeType : uint8_t { kMob, kNpc };

// A Map.wz life whose limitedname is this belongs to no event
inline constexpr std::string_view kNoLifeLimitedName = "-1";

// One Map.wz life/<n> spawn point
struct FieldLife {
  LifeType type = LifeType::kMob;
  int32_t id = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t cy = 0;
  int32_t fh = 0;
  int32_t rx0 = 0;
  int32_t rx1 = 0;
  int32_t mob_time = 0;
  int32_t mob_alive_req = 0;
  int32_t regen_start = 0;
  std::string_view limited_name;
  bool flip = false;
  bool hide = false;
  bool mob_time_on_die = false;
  bool use_day = false;
  bool use_night = false;
  bool dummy = false;
};

// One Map.wz reactor/<n> placement
struct FieldReactor {
  int32_t id = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t reactor_time = 0;
  std::string_view name;
  bool flip = false;
  bool phantom_forest = false;
};

struct AreaInfo {
  std::string_view name;
  int32_t x1 = 0;
  int32_t y1 = 0;
  int32_t x2 = 0;
  int32_t y2 = 0;
  std::string_view team;
};

struct FieldSeat {
  int32_t sn = 0;
  WzVector position;
};

// Map.wz directionInfo holds at most 5 nodes (0-4) in a field
inline constexpr size_t kMaxDirectionNodes = 32;
// Map.wz directionInfo EventQ holds at most 2 names per node
inline constexpr size_t kMaxDirectionNodeEvents = 4;

// Map.wz directionInfo/<n>. CInGameDirectionNodeInfo::Load reads x and y only
struct DirectionNode {
  uint8_t index = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t forced_input = 0;
  // EventQ: the field scripts the server runs, by collision count
  std::array<std::string_view, kMaxDirectionNodeEvents> event_q{};
  uint8_t event_count = 0;

  [[nodiscard]] std::span<const std::string_view> events() const {
    return std::span(event_q).first(event_count);
  }
};

inline constexpr size_t kMaxFieldTemplateTaggedObjects = 64;

struct TaggedObject {
  std::string_view tag;
  int32_t x = 0;
  int32_t y = 0;
};

class FieldTemplate {
 public:
  [[nodiscard]] int32_t field_id() const { return field_id_; }

#define LONEMS_FIELD_INFO_GETTER(accessor, key) \
  [[nodiscard]] int32_t accessor() const { return accessor##_; }
  LONEMS_FIELD_INFO_INTS(LONEMS_FIELD_INFO_GETTER)
#undef LONEMS_FIELD_INFO_GETTER
#define LONEMS_FIELD_INFO_GETTER(accessor, key) \
  [[nodiscard]] double accessor() const { return accessor##_; }
  LONEMS_FIELD_INFO_DOUBLES(LONEMS_FIELD_INFO_GETTER)
#undef LONEMS_FIELD_INFO_GETTER
#define LONEMS_FIELD_INFO_GETTER(accessor, key) \
  [[nodiscard]] std::string_view accessor() const { return accessor##_; }
  LONEMS_FIELD_INFO_STRINGS(LONEMS_FIELD_INFO_GETTER)
#undef LONEMS_FIELD_INFO_GETTER

  // Sorted by sn
  [[nodiscard]] std::span<const StaticFoothold> footholds() const {
    return footholds_;
  }
  [[nodiscard]] std::span<const LadderOrRope> ladder_ropes() const {
    return ladder_ropes_;
  }
  [[nodiscard]] std::span<const Portal> portals() const { return portals_; }
  [[nodiscard]] std::span<const FieldLife> lives() const { return lives_; }
  [[nodiscard]] std::span<const FieldReactor> reactors() const {
    return reactors_;
  }
  [[nodiscard]] std::span<const AreaInfo> areas() const { return areas_; }
  [[nodiscard]] std::span<const FieldSeat> seats() const { return seats_; }
  [[nodiscard]] std::span<const TaggedObject> tagged_objects() const {
    return tagged_objects_;
  }
  [[nodiscard]] std::span<const DirectionNode> direction_nodes() const {
    return direction_nodes_;
  }
  [[nodiscard]] const DirectionNode* GetDirectionNode(int32_t index) const;

  [[nodiscard]] const StaticFoothold* GetFoothold(int32_t sn) const;
  [[nodiscard]] const Portal* GetPortalByName(std::string_view name) const;

  // The map's own image and its info dir, for keys not typed above
  [[nodiscard]] WzProperty property() const { return property_; }
  [[nodiscard]] WzProperty info() const { return property_["info"]; }
  // Where the sections above came from: the linked map's image when this
  // map has info/link and no section of its own, otherwise property()
  [[nodiscard]] WzProperty section_property(std::string_view section) const;

 private:
  friend class FieldInfo;

  int32_t field_id_ = 0;
#define LONEMS_FIELD_INFO_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_FIELD_INFO_INTS(LONEMS_FIELD_INFO_MEMBER)
#undef LONEMS_FIELD_INFO_MEMBER
#define LONEMS_FIELD_INFO_MEMBER(accessor, key) double accessor##_ = 0;
  LONEMS_FIELD_INFO_DOUBLES(LONEMS_FIELD_INFO_MEMBER)
#undef LONEMS_FIELD_INFO_MEMBER
#define LONEMS_FIELD_INFO_MEMBER(accessor, key) std::string_view accessor##_;
  LONEMS_FIELD_INFO_STRINGS(LONEMS_FIELD_INFO_MEMBER)
#undef LONEMS_FIELD_INFO_MEMBER

  WzProperty property_;
  WzProperty link_property_;
  std::span<const StaticFoothold> footholds_;
  std::span<const LadderOrRope> ladder_ropes_;
  std::span<const Portal> portals_;
  std::span<const FieldLife> lives_;
  std::span<const FieldReactor> reactors_;
  std::span<const AreaInfo> areas_;
  std::span<const FieldSeat> seats_;
  std::span<const DirectionNode> direction_nodes_;
  std::span<const TaggedObject> tagged_objects_;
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
  size_t direction_nodes = 0;
  size_t tagged_objects = 0;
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

  [[nodiscard]] const FieldTemplate* GetField(int32_t field_id) const;
  [[nodiscard]] std::span<const FieldTemplate> fields() const {
    return fields_;
  }
  [[nodiscard]] const FieldInfoStats& stats() const { return stats_; }
  // True for a field a Map.wz WorldMap spot lists under mapNo
  [[nodiscard]] bool IsWorldMapField(int32_t field_id) const;

 private:
  FieldInfo() = default;

  static void LoadInfo(FieldTemplate& field, WzProperty info);

  std::vector<FieldTemplate> fields_;
  std::vector<int32_t> world_map_fields_;
  std::vector<StaticFoothold> footholds_;
  std::vector<LadderOrRope> ladder_ropes_;
  std::vector<Portal> portals_;
  std::vector<FieldLife> lives_;
  std::vector<FieldReactor> reactors_;
  std::vector<AreaInfo> areas_;
  std::vector<FieldSeat> seats_;
  std::vector<DirectionNode> direction_nodes_;
  std::vector<TaggedObject> tagged_objects_;
  FieldInfoStats stats_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_FIELD_INFO_H_
