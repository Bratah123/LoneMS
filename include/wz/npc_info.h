#ifndef LONEMS_WZ_NPC_INFO_H_
#define LONEMS_WZ_NPC_INFO_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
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

namespace detail {

struct NpcInfoData {
  const WzPackage* package = nullptr;
  std::vector<NpcScript> scripts;
};

}  // namespace detail

class NpcTemplate {
 public:
  [[nodiscard]] int32_t template_id() const noexcept { return template_id_; }

  [[nodiscard]] int32_t hide_name() const noexcept {
    return Flag(FlagBit::kHideName);
  }
  [[nodiscard]] int32_t hide() const noexcept { return Flag(FlagBit::kHide); }
  [[nodiscard]] int32_t dc_left() const noexcept { return dc_left_; }
  [[nodiscard]] int32_t dc_top() const noexcept { return dc_top_; }
  [[nodiscard]] int32_t dc_right() const noexcept { return dc_right_; }
  [[nodiscard]] int32_t dc_bottom() const noexcept { return dc_bottom_; }
  [[nodiscard]] int32_t dc_mark() const noexcept {
    return Flag(FlagBit::kDcMark);
  }
  [[nodiscard]] int32_t force_move() const noexcept {
    return Flag(FlagBit::kForceMove);
  }
  [[nodiscard]] int32_t imitate() const noexcept { return imitate_; }
  [[nodiscard]] int32_t shop() const noexcept { return Flag(FlagBit::kShop); }
  [[nodiscard]] int32_t no_npc_shop() const noexcept {
    return Flag(FlagBit::kNoNpcShop);
  }
  [[nodiscard]] int32_t talk_mouse_only() const noexcept {
    return Flag(FlagBit::kTalkMouseOnly);
  }
  [[nodiscard]] int32_t component_npc() const noexcept {
    return Flag(FlagBit::kComponentNpc);
  }
  [[nodiscard]] int32_t zero_component_npc() const noexcept {
    return zero_component_npc_;
  }
  [[nodiscard]] int32_t trunk_put() const noexcept { return trunk_put_; }
  [[nodiscard]] int32_t trunk_get() const noexcept { return trunk_get_; }
  [[nodiscard]] int32_t storebank() const noexcept {
    return Flag(FlagBit::kStorebank);
  }
  [[nodiscard]] int32_t parcel() const noexcept {
    return Flag(FlagBit::kParcel);
  }
  [[nodiscard]] int32_t guild_rank() const noexcept {
    return Flag(FlagBit::kGuildRank);
  }
  [[nodiscard]] int32_t fame_family() const noexcept {
    return Flag(FlagBit::kFameFamily);
  }
  [[nodiscard]] int32_t rps_game() const noexcept {
    return Flag(FlagBit::kRpsGame);
  }
  [[nodiscard]] int32_t quiz_score_quest() const noexcept {
    return quiz_score_quest_;
  }
  [[nodiscard]] int32_t soul_stone_purify() const noexcept {
    return Flag(FlagBit::kSoulStonePurify);
  }
  [[nodiscard]] int32_t pvp_ranking_display() const noexcept {
    return Flag(FlagBit::kPvpRankingDisplay);
  }
  [[nodiscard]] int32_t maple_tv() const noexcept {
    return Flag(FlagBit::kMapleTv);
  }
  [[nodiscard]] int32_t maple_tv_msg_x() const noexcept {
    return maple_tv_msg_x_;
  }
  [[nodiscard]] int32_t maple_tv_msg_y() const noexcept {
    return maple_tv_msg_y_;
  }
  [[nodiscard]] int32_t maple_tv_ad_x() const noexcept {
    return maple_tv_ad_x_;
  }
  [[nodiscard]] int32_t maple_tv_ad_y() const noexcept {
    return maple_tv_ad_y_;
  }
  [[nodiscard]] int32_t quest_icon_pre_start() const noexcept {
    return quest_icon_pre_start_;
  }
  [[nodiscard]] int32_t quest_icon_perform() const noexcept {
    return quest_icon_perform_;
  }
  [[nodiscard]] int32_t quest_icon_complete() const noexcept {
    return quest_icon_complete_;
  }
  [[nodiscard]] int32_t quarter_view_y_offset() const noexcept {
    return quarter_view_y_offset_;
  }
  [[nodiscard]] int32_t float_() const noexcept {
    return Flag(FlagBit::kFloat);
  }
  [[nodiscard]] int32_t speed() const noexcept { return speed_; }
  [[nodiscard]] int32_t cash() const noexcept { return Flag(FlagBit::kCash); }
  [[nodiscard]] int32_t link() const noexcept { return link_; }

  [[nodiscard]] std::string_view quest() const noexcept {
    return ResolveString(quest_offset_);
  }
  [[nodiscard]] std::string_view name() const noexcept {
    return ResolveString(name_offset_);
  }
  [[nodiscard]] std::string_view repeat_effect_uol() const noexcept {
    return ResolveString(repeat_effect_uol_offset_);
  }

  [[nodiscard]] std::span<const NpcScript> scripts() const noexcept {
    return script_count_ == 0
               ? std::span<const NpcScript>{}
               : std::span<const NpcScript>{
                     data_->scripts.data() + script_offset_, script_count_};
  }
  // CNpcTemplate::RegisterNpc 0xB71910 +0xC. The (linked) image has "move"
  [[nodiscard]] bool move() const noexcept {
    return Flag(FlagBit::kMove) != 0;
  }

 private:
  friend class NpcInfo;

  enum class FlagBit : uint8_t {
    kHideName = 0,
    kHide,
    kDcMark,
    kForceMove,
    kShop,
    kNoNpcShop,
    kTalkMouseOnly,
    kComponentNpc,
    kStorebank,
    kParcel,
    kGuildRank,
    kFameFamily,
    kRpsGame,
    kSoulStonePurify,
    kPvpRankingDisplay,
    kMapleTv,
    kFloat,
    kCash,
    kMove,
  };

  [[nodiscard]] int32_t Flag(const FlagBit bit) const noexcept {
    return static_cast<int32_t>((flags_ >> std::to_underlying(bit)) & 1U);
  }

  [[nodiscard]] std::string_view ResolveString(
      const uint32_t offset) const noexcept {
    return offset == 0 ? std::string_view{} : data_->package->string(offset);
  }

  const detail::NpcInfoData* data_ = nullptr;
  int32_t template_id_ = 0;
  int32_t link_ = 0;
  uint32_t flags_ = 0;
  uint32_t quest_offset_ = 0;
  uint32_t name_offset_ = 0;
  uint32_t repeat_effect_uol_offset_ = 0;
  uint32_t script_offset_ = 0;
  int16_t dc_left_ = 0;
  int16_t dc_top_ = 0;
  int16_t dc_right_ = 0;
  int16_t dc_bottom_ = 0;
  int16_t trunk_put_ = 0;
  int16_t trunk_get_ = 0;
  int16_t quiz_score_quest_ = 0;
  int16_t maple_tv_msg_x_ = 0;
  int16_t maple_tv_msg_y_ = 0;
  int16_t maple_tv_ad_x_ = 0;
  int16_t maple_tv_ad_y_ = 0;
  int16_t quarter_view_y_offset_ = 0;
  uint16_t script_count_ = 0;
  int8_t imitate_ = 0;
  int8_t zero_component_npc_ = 0;
  int8_t quest_icon_pre_start_ = 0;
  int8_t quest_icon_perform_ = 0;
  int8_t quest_icon_complete_ = 0;
  int8_t speed_ = 0;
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

  [[nodiscard]] const NpcTemplate* GetNpcTemplate(
      const int32_t template_id) const noexcept {
    size_t len = npc_ids_.size();
    if (len == 0) {
      return nullptr;
    }
    const int32_t* base = npc_ids_.data();
    while (len > 1) {
      const size_t half = len >> 1;
      base += (base[half] <= template_id) ? half : 0;
      len -= half;
    }
    return *base == template_id
               ? &npcs_[static_cast<size_t>(base - npc_ids_.data())]
               : nullptr;
  }
  [[nodiscard]] std::span<const NpcTemplate> npcs() const { return npcs_; }

 private:
  NpcInfo() = default;

  std::vector<int32_t> npc_ids_;
  std::vector<NpcTemplate> npcs_;
  std::unique_ptr<detail::NpcInfoData> data_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_NPC_INFO_H_
