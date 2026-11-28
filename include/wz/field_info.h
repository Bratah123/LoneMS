#ifndef LONEMS_WZ_FIELD_INFO_H_
#define LONEMS_WZ_FIELD_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "util/flat_int_index.h"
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
  F(is_fix_dec, "isFixDec")                        \
  F(is_dec_view, "isDecView")                      \
  F(dec_rate, "decRate")                           \
  F(inc_interval, "incInterval")                   \
  F(inc_mp_r, "incMPr")                            \
  F(protect_item, "protectItem")                   \
  F(escort_min_time, "EscortMinTime")              \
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
  F(no_follow_character, "nofollowCharacter")      \
  F(limit_on_off_equip, "limitOnOffEquip")         \
  F(star_planet, "StarPlanet")                     \
  F(usable_quarter_view_riding, "usableQuarterViewRiding")

#define LONEMS_FIELD_INFO_DOUBLES(F) \
  F(mob_rate, "mobRate")             \
  F(recovery, "recovery")            \
  F(fs, "fs")

#define LONEMS_FIELD_INFO_STRINGS(F)            \
  F(bgm, "bgm")                                 \
  F(map_mark, "mapMark")                        \
  F(on_user_enter, "onUserEnter")               \
  F(on_first_user_enter, "onFirstUserEnter")    \
  F(field_script, "fieldScript")                \
  F(reactor_shuffle_name, "reactorShuffleName") \
  F(map_name, "mapName")                        \
  F(street_name, "streetName")                  \
  F(map_desc, "mapDesc")                        \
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

// Map.wz portal type 0 is a start point (sp), where CField puts a new user
inline constexpr int32_t kStartPointPortalType = 0;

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

// 992022000 cloud11 spans 16 footholds over its four objects
inline constexpr size_t kMaxTaggedObjectRegenFootholds = 24;
inline constexpr size_t kMaxTaggedObjectRegens = 64;

// Map.wz info/taggedObjRegenInfo/<n>, seconds. The client reads none of it
struct TaggedObjectRegen {
  std::string_view tag;
  int32_t remove_time = 0;
  int32_t regen_time = 0;
  int32_t foot_hold_off_y = 0;
  // Resolved at load from the objects that carry the tag
  std::array<int16_t, kMaxTaggedObjectRegenFootholds> foothold{};
  uint8_t foothold_count = 0;

  [[nodiscard]] std::span<const int16_t> footholds() const {
    return std::span(foothold).first(foothold_count);
  }
};

inline constexpr size_t kMaxMobTeleportPoints = 16;

// Map.wz mobTeleport/<n>, the points a guardian teleports to
struct MobTeleportPoint {
  int32_t x = 0;
  int32_t y = 0;
};

// v162 noSkill lists run past 100 ids (620103100 holds 111)
inline constexpr size_t kMaxNoSkillEntries = 256;

// Map.wz noSkill. CField::IsSkillForbidden 0x790350 reads it
struct NoSkillInfo {
  // Job advancements 1-4, by Field::SkillInfo::IsSkill 0x880F80
  std::span<const int32_t> classes;
  std::span<const int32_t> skills;

  [[nodiscard]] bool empty() const { return classes.empty() && skills.empty(); }
};

// Crimson Sky fields hold one, 924045000 holds four
inline constexpr size_t kMaxBuffZones = 8;

// Map.wz BuffZone/<name>: server data, the client reads none of it
struct BuffZoneInfo {
  std::string_view name;
  int32_t x1 = 0;
  int32_t y1 = 0;
  int32_t x2 = 0;
  int32_t y2 = 0;
  int32_t item_id = 0;
  int32_t interval_seconds = 0;
  // Its meaning is unknown, kept as data
  int32_t duration = 0;
  std::string_view msg;
};

// 924045006 holds 16 rows
inline constexpr size_t kMaxFieldAttackObjSpawns = 32;

// Map.wz info/fieldAttackObj/<n>, server data the client never reads
struct FieldAttackObjSpawn {
  int32_t template_id = 0;
  // regenObjTag, one entry of a tagged object's comma separated tags
  std::string_view tag;
  // Resolved at load from the object that carries the tag
  int32_t x = 0;
  int32_t y = 0;
  bool anchored = false;
  // Seconds, with an inferred meaning
  int32_t regen_time = 0;
  int32_t destroy_time = 0;
  bool flip = false;
};

// Distinct (damage, disease, level) entries one field's objs place
inline constexpr size_t kMaxFieldObstacles = 32;

// A disease obstacle obj (CMapLoadable::MakeObstacles 0xA50CA0)
struct ObstacleInfo {
  int32_t damage = 0;
  int32_t disease = 0;
  int32_t level = 0;
};

// The most nodes of one Map.wz nodeInfo (992019000 and 992048000 hold 47)
inline constexpr size_t kMaxEscortNodes = 64;
// The most edges of one nodeInfo node (992019000 node 34 has 4)
inline constexpr size_t kMaxEscortNodeEdges = 8;
// The most sayInfo lines of one stopInfo (921120300 has 7)
inline constexpr size_t kMaxEscortSayLines = 8;

// nodeInfo/<n>/attr. CMob::OnEscortFullPath 0xAB4A30 -> EscortDest nAttr
enum class EscortNodeAttr : int32_t {
  kWalk = 0,
  kLadder = 1,
  kStop = 2,
};

// nodeInfo/<n>/stopInfo/sayInfo/<i>
struct EscortSayLine {
  std::string_view say;
  std::string_view act;
};

// nodeInfo/<n>/stopInfo. Durations are seconds
struct EscortStopInfo {
  int32_t stop_duration = 0;
  int32_t say_tic = 0;
  int32_t chat_balloon = 0;
  bool is_weather = false;
  bool is_repeat = false;
  bool is_random = false;
  std::array<EscortSayLine, kMaxEscortSayLines> say_info{};
  uint8_t say_count = 0;

  [[nodiscard]] std::span<const EscortSayLine> says() const {
    return std::span(say_info).first(say_count);
  }
};

// nodeInfo/<n>. The node edge lists repeat edgeInfo in every map
struct EscortNode {
  int32_t key = 0;
  int32_t x = 0;
  int32_t y = 0;
  EscortNodeAttr attr = EscortNodeAttr::kWalk;
  std::array<int32_t, kMaxEscortNodeEdges> edge{};
  uint8_t edge_count = 0;
  bool has_stop = false;
  EscortStopInfo stop;

  [[nodiscard]] std::span<const int32_t> edges() const {
    return std::span(edge).first(edge_count);
  }
};

// Map.wz nodeInfo, the escort graph. The client reads none of it
struct EscortNodeInfo {
  int32_t start = 0;
  int32_t end = 0;
  // Sorted by key
  std::span<const EscortNode> nodes;

  [[nodiscard]] bool empty() const { return nodes.empty(); }
  [[nodiscard]] const EscortNode* GetNode(int32_t key) const;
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
  [[nodiscard]] std::span<const TaggedObjectRegen> tagged_object_regens()
      const {
    return tagged_object_regens_;
  }
  [[nodiscard]] std::span<const MobTeleportPoint> mob_teleport_points() const {
    return mob_teleport_points_;
  }
  [[nodiscard]] const NoSkillInfo& no_skill() const { return no_skill_; }
  // Map.wz onlyUseSkill, read by CField::IsOnlyUseSkill 0x783C60
  [[nodiscard]] const NoSkillInfo& only_use_skill() const {
    return only_use_skill_;
  }
  [[nodiscard]] std::span<const int32_t> permitted_skills() const {
    return permitted_skills_;
  }
  [[nodiscard]] bool IsSkillPermitted(int32_t skill_id) const;
  [[nodiscard]] std::span<const DirectionNode> direction_nodes() const {
    return direction_nodes_;
  }
  [[nodiscard]] const DirectionNode* GetDirectionNode(int32_t index) const;
  [[nodiscard]] const EscortNodeInfo& escort_node_info() const {
    return escort_node_info_;
  }
  [[nodiscard]] std::span<const BuffZoneInfo> buff_zones() const {
    return buff_zones_;
  }
  [[nodiscard]] std::span<const ObstacleInfo> obstacles() const {
    return obstacles_;
  }
  [[nodiscard]] std::span<const FieldAttackObjSpawn> field_attack_obj_spawns()
      const {
    return field_attack_obj_spawns_;
  }
  // CVecCtrlUser::IsPermitMapFlyingSkill 0x141BFA0: fly and needSkillForFly
  [[nodiscard]] bool IsPermitMapFlyingSkill() const {
    return fly_ != 0 && need_skill_for_fly_ != 0;
  }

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
  std::span<const TaggedObjectRegen> tagged_object_regens_;
  std::span<const MobTeleportPoint> mob_teleport_points_;
  NoSkillInfo no_skill_;
  NoSkillInfo only_use_skill_;
  std::span<const int32_t> permitted_skills_;
  EscortNodeInfo escort_node_info_;
  std::span<const BuffZoneInfo> buff_zones_;
  std::span<const ObstacleInfo> obstacles_;
  std::span<const FieldAttackObjSpawn> field_attack_obj_spawns_;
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
  size_t escort_nodes = 0;
  size_t buff_zones = 0;
  size_t obstacles = 0;
  size_t field_attack_obj_spawns = 0;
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
  util::FlatIntIndex field_index_;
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
  std::vector<TaggedObjectRegen> tagged_object_regens_;
  std::vector<MobTeleportPoint> mob_teleport_points_;
  std::vector<int32_t> no_skill_values_;
  std::vector<EscortNode> escort_nodes_;
  std::vector<BuffZoneInfo> buff_zones_;
  std::vector<ObstacleInfo> obstacles_;
  std::vector<FieldAttackObjSpawn> field_attack_obj_spawns_;
  FieldInfoStats stats_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_FIELD_INFO_H_
