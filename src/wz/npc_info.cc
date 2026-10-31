#include "wz/npc_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

std::optional<int32_t> ParseStemId(const std::string_view stem) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(stem.data(), stem.data() + stem.size(), value);
  if (error != std::errc{} || end != stem.data() + stem.size()) {
    return std::nullopt;
  }
  return value;
}

template <typename Narrow>
Narrow CheckedNarrow(const int32_t value, const std::string_view key,
                     const int32_t template_id) {
  if (!std::in_range<Narrow>(value)) {
    throw std::runtime_error(std::format(
        "Npc.wz npc {}: info/{}={} overflows narrowed type", template_id, key,
        value));
  }
  return static_cast<Narrow>(value);
}

uint8_t CheckedBit(const int32_t value, const std::string_view key,
                   const int32_t template_id) {
  if (value != 0 && value != 1) {
    throw std::runtime_error(std::format(
        "Npc.wz npc {}: info/{}={} is not a 0/1 flag", template_id, key,
        value));
  }
  return static_cast<uint8_t>(value);
}

uint32_t StringOffset(const std::string_view text, const char* string_base) {
  return text.empty() ? 0U : static_cast<uint32_t>(text.data() - string_base);
}

struct OwnImageMove {
  std::string_view stem;
  bool has_move = false;
};

struct PendingMoveLink {
  int32_t template_id = 0;
  std::string_view link_stem;
  bool own_move = false;
};

}  // namespace

NpcInfo NpcInfo::Load(const WzPackage& npc_wz) {
  NpcInfo info;
  info.data_ = std::make_unique<detail::NpcInfoData>();
  detail::NpcInfoData& data = *info.data_;
  data.package = &npc_wz;
  const char* const string_base =
      npc_wz.node_count() != 0 ? npc_wz.string(0).data() : nullptr;

  info.npcs_.reserve(5600);
  data.scripts.reserve(2200);
  std::vector<OwnImageMove> own_moves;
  own_moves.reserve(5600);
  std::vector<PendingMoveLink> pending_links;
  pending_links.reserve(256);

  using B = NpcTemplate::FlagBit;
  for (const WzProperty image : npc_wz.root()) {
    std::string_view stem = image.name();
    if (!stem.ends_with(".img")) {
      continue;
    }
    stem.remove_suffix(4);
    const std::optional<int32_t> template_id = ParseStemId(stem);
    if (!template_id) {
      continue;
    }
    const int32_t id = *template_id;

    WzProperty npc_info;
    bool own_move = false;
    for (const WzProperty child : image) {
      const std::string_view key = child.name();
      if (key == "info") {
        npc_info = child;
      } else if (key == "move") {
        own_move = true;
      }
    }
    own_moves.push_back({.stem = stem, .has_move = own_move});

    NpcTemplate npc;
    npc.data_ = &data;
    npc.template_id_ = id;

    auto set_flag = [&](const B bit, const WzProperty child,
                        const std::string_view key) {
      const uint32_t mask = uint32_t{1} << std::to_underlying(bit);
      if (CheckedBit(child.GetInt(0), key, id) != 0) {
        npc.flags_ |= mask;
      } else {
        npc.flags_ &= ~mask;
      }
    };

    std::string_view link_str;
    WzProperty script_dir;
    if (npc_info.valid()) {
      for (const WzProperty child : npc_info) {
        const std::string_view key = child.name();
        switch (key.size()) {
          case 4:
            if (key == "hide") {
              set_flag(B::kHide, child, key);
            } else if (key == "shop") {
              set_flag(B::kShop, child, key);
            } else if (key == "cash") {
              set_flag(B::kCash, child, key);
            } else if (key == "link") {
              npc.link_ = child.GetInt(0);
              link_str = child.GetString();
            } else if (key == "name") {
              npc.name_offset_ = StringOffset(child.GetString(), string_base);
            }
            break;
          case 5:
            if (key == "dcTop") {
              npc.dc_top_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "float") {
              set_flag(B::kFloat, child, key);
            } else if (key == "speed") {
              npc.speed_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
            } else if (key == "quest") {
              npc.quest_offset_ = StringOffset(child.GetString(), string_base);
            }
            break;
          case 6:
            if (key == "dcLeft") {
              npc.dc_left_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "dcMark") {
              set_flag(B::kDcMark, child, key);
            } else if (key == "parcel") {
              set_flag(B::kParcel, child, key);
            } else if (key == "script") {
              script_dir = child;
            }
            break;
          case 7:
            if (key == "dcRight") {
              npc.dc_right_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "imitate") {
              npc.imitate_ = CheckedNarrow<int8_t>(child.GetInt(0), key, id);
            } else if (key == "rpsGame") {
              set_flag(B::kRpsGame, child, key);
            } else if (key == "MapleTV") {
              set_flag(B::kMapleTv, child, key);
            }
            break;
          case 8:
            if (key == "hideName") {
              set_flag(B::kHideName, child, key);
            } else if (key == "dcBottom") {
              npc.dc_bottom_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "trunkPut") {
              npc.trunk_put_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "trunkGet") {
              npc.trunk_get_ = CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            }
            break;
          case 9:
            if (key == "forceMove") {
              set_flag(B::kForceMove, child, key);
            } else if (key == "noNpcShop") {
              set_flag(B::kNoNpcShop, child, key);
            } else if (key == "storebank") {
              set_flag(B::kStorebank, child, key);
            } else if (key == "guildRank") {
              set_flag(B::kGuildRank, child, key);
            }
            break;
          case 10:
            if (key == "fameFamily") {
              set_flag(B::kFameFamily, child, key);
            } else if (key == "MapleTVadX") {
              npc.maple_tv_ad_x_ =
                  CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "MapleTVadY") {
              npc.maple_tv_ad_y_ =
                  CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            }
            break;
          case 11:
            if (key == "MapleTVmsgX") {
              npc.maple_tv_msg_x_ =
                  CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            } else if (key == "MapleTVmsgY") {
              npc.maple_tv_msg_y_ =
                  CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            }
            break;
          case 12:
            if (key == "componentNPC") {
              set_flag(B::kComponentNpc, child, key);
            }
            break;
          case 13:
            if (key == "talkMouseOnly") {
              set_flag(B::kTalkMouseOnly, child, key);
            }
            break;
          case 14:
            if (key == "quizScoreQuest") {
              npc.quiz_score_quest_ =
                  CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            }
            break;
          case 15:
            if (key == "SoulStonePurify") {
              set_flag(B::kSoulStonePurify, child, key);
            } else if (key == "repeatEffectUOL") {
              npc.repeat_effect_uol_offset_ =
                  StringOffset(child.GetString(), string_base);
            }
            break;
          case 16:
            if (key == "zeroComponentNPC") {
              npc.zero_component_npc_ =
                  CheckedNarrow<int8_t>(child.GetInt(0), key, id);
            } else if (key == "questIconPerform") {
              npc.quest_icon_perform_ =
                  CheckedNarrow<int8_t>(child.GetInt(0), key, id);
            }
            break;
          case 17:
            if (key == "PvPRankingDisplay") {
              set_flag(B::kPvpRankingDisplay, child, key);
            } else if (key == "questIconPreStart") {
              npc.quest_icon_pre_start_ =
                  CheckedNarrow<int8_t>(child.GetInt(0), key, id);
            } else if (key == "questIconComplete") {
              npc.quest_icon_complete_ =
                  CheckedNarrow<int8_t>(child.GetInt(0), key, id);
            }
            break;
          case 18:
            if (key == "quarterViewYOffset") {
              npc.quarter_view_y_offset_ =
                  CheckedNarrow<int16_t>(child.GetInt(0), key, id);
            }
            break;
          default:
            break;
        }
      }
    }

    if (link_str.empty()) {
      if (own_move) {
        npc.flags_ |= (uint32_t{1} << std::to_underlying(B::kMove));
      }
    } else {
      pending_links.push_back(
          {.template_id = id, .link_stem = link_str, .own_move = own_move});
    }

    const auto first_script = static_cast<uint32_t>(data.scripts.size());
    for (const WzProperty script : script_dir) {
      if (script.type() != WzNodeType::kDirectory) {
        continue;
      }
      NpcScript s;
      for (const WzProperty child : script) {
        const std::string_view key = child.name();
        if (key == "script") {
          s.script = child.GetString();
        } else if (key == "start") {
          s.start = child.GetInt(0);
        } else if (key == "end") {
          s.end = child.GetInt(0);
        }
      }
      data.scripts.push_back(s);
    }
    const size_t added = data.scripts.size() - first_script;
    if (added > std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error(
          std::format("Npc.wz npc {}: script count overflows uint16", id));
    }
    npc.script_offset_ = first_script;
    npc.script_count_ = static_cast<uint16_t>(added);
    info.npcs_.push_back(npc);
  }

  data.scripts.shrink_to_fit();
  info.npcs_.shrink_to_fit();
  std::ranges::sort(info.npcs_, {}, &NpcTemplate::template_id_);
  for (size_t i = 0; i + 1 < info.npcs_.size(); ++i) {
    if (info.npcs_[i].template_id_ == info.npcs_[i + 1].template_id_) {
      throw std::runtime_error(std::format("Npc.wz npc {} appears twice",
                                           info.npcs_[i].template_id_));
    }
  }
  info.npc_ids_.resize(info.npcs_.size());
  for (size_t i = 0; i < info.npcs_.size(); ++i) {
    info.npc_ids_[i] = info.npcs_[i].template_id_;
  }
  info.npc_ids_.shrink_to_fit();

  // CNpcTemplate::RegisterNpc 0xB71910 reads actions from Npc/<info/link>.img
  std::ranges::sort(own_moves, {}, &OwnImageMove::stem);
  for (const PendingMoveLink& pending : pending_links) {
    const auto target = std::ranges::lower_bound(
        own_moves, pending.link_stem, {}, &OwnImageMove::stem);
    const bool moves =
        target != own_moves.end() && target->stem == pending.link_stem
            ? target->has_move
            : pending.own_move;
    if (!moves) {
      continue;
    }
    const auto it = std::ranges::lower_bound(info.npc_ids_, pending.template_id);
    if (it != info.npc_ids_.end() && *it == pending.template_id) {
      info.npcs_[static_cast<size_t>(it - info.npc_ids_.begin())].flags_ |=
          (uint32_t{1} << std::to_underlying(B::kMove));
    }
  }

  return info;
}

const NpcInfo& NpcInfo::Get() { return GameData::Get().npc_info(); }

}  // namespace lonems::wz
