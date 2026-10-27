#ifndef LONEMS_WZ_NPC_INFO_H_
#define LONEMS_WZ_NPC_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#define LONEMS_NPC_INFO_INTS(F)                  \
  F(hide_name, "hideName")                       \
  F(hide, "hide")                                \
  F(dc_left, "dcLeft")                           \
  F(dc_top, "dcTop")                             \
  F(dc_right, "dcRight")                         \
  F(dc_bottom, "dcBottom")                       \
  F(dc_mark, "dcMark")                           \
  F(force_move, "forceMove")                     \
  F(imitate, "imitate")                          \
  F(shop, "shop")                                \
  F(no_npc_shop, "noNpcShop")                    \
  F(talk_mouse_only, "talkMouseOnly")            \
  F(component_npc, "componentNPC")               \
  F(zero_component_npc, "zeroComponentNPC")      \
  F(trunk_put, "trunkPut")                       \
  F(trunk_get, "trunkGet")                       \
  F(storebank, "storebank")                      \
  F(parcel, "parcel")                            \
  F(guild_rank, "guildRank")                     \
  F(fame_family, "fameFamily")                   \
  F(rps_game, "rpsGame")                         \
  F(quiz_score_quest, "quizScoreQuest")          \
  F(soul_stone_purify, "SoulStonePurify")        \
  F(pvp_ranking_display, "PvPRankingDisplay")    \
  F(maple_tv, "MapleTV")                         \
  F(maple_tv_msg_x, "MapleTVmsgX")               \
  F(maple_tv_msg_y, "MapleTVmsgY")               \
  F(maple_tv_ad_x, "MapleTVadX")                 \
  F(maple_tv_ad_y, "MapleTVadY")                 \
  F(quest_icon_pre_start, "questIconPreStart")   \
  F(quest_icon_perform, "questIconPerform")      \
  F(quest_icon_complete, "questIconComplete")    \
  F(quarter_view_y_offset, "quarterViewYOffset") \
  F(float_, "float")                             \
  F(speed, "speed")                              \
  F(cash, "cash")                                \
  F(link, "link")

#define LONEMS_NPC_INFO_STRINGS(F) \
  F(quest, "quest")                \
  F(name, "name")                  \
  F(repeat_effect_uol, "repeatEffectUOL")

// One Npc.wz info/script/<n>: the script and its optional date window
struct NpcScript {
  std::string_view script;
  int32_t start = 0;
  int32_t end = 0;
};

class NpcTemplate {
 public:
  [[nodiscard]] int32_t template_id() const { return template_id_; }

#define LONEMS_NPC_GETTER(accessor, key) \
  [[nodiscard]] int32_t accessor() const { return accessor##_; }
  LONEMS_NPC_INFO_INTS(LONEMS_NPC_GETTER)
#undef LONEMS_NPC_GETTER
#define LONEMS_NPC_GETTER(accessor, key) \
  [[nodiscard]] std::string_view accessor() const { return accessor##_; }
  LONEMS_NPC_INFO_STRINGS(LONEMS_NPC_GETTER)
#undef LONEMS_NPC_GETTER

  [[nodiscard]] std::span<const NpcScript> scripts() const { return scripts_; }
  // CNpcTemplate::RegisterNpc 0xB71910 +0xC. The (linked) image has "move"
  [[nodiscard]] bool move() const { return move_; }

  [[nodiscard]] WzProperty property() const { return property_; }
  [[nodiscard]] WzProperty info() const { return property_["info"]; }

 private:
  friend class NpcInfo;

  int32_t template_id_ = 0;
#define LONEMS_NPC_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_NPC_INFO_INTS(LONEMS_NPC_MEMBER)
#undef LONEMS_NPC_MEMBER
#define LONEMS_NPC_MEMBER(accessor, key) std::string_view accessor##_;
  LONEMS_NPC_INFO_STRINGS(LONEMS_NPC_MEMBER)
#undef LONEMS_NPC_MEMBER
  WzProperty property_;
  std::span<const NpcScript> scripts_;
  bool move_ = false;
};

// Every Npc.wz/<id>.img. Strings view the package's mapped cache
class NpcInfo {
 public:
  [[nodiscard]] static NpcInfo Load(const WzPackage& npc_wz);
  [[nodiscard]] static const NpcInfo& Get();

  NpcInfo(const NpcInfo&) = delete;
  NpcInfo& operator=(const NpcInfo&) = delete;
  NpcInfo(NpcInfo&&) noexcept = default;
  NpcInfo& operator=(NpcInfo&&) noexcept = default;
  ~NpcInfo() = default;

  [[nodiscard]] const NpcTemplate* GetNpcTemplate(int32_t template_id) const;
  [[nodiscard]] std::span<const NpcTemplate> npcs() const { return npcs_; }

 private:
  NpcInfo() = default;

  std::vector<NpcTemplate> npcs_;
  std::vector<NpcScript> scripts_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_NPC_INFO_H_
