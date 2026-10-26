#ifndef LONEMS_GAME_CHARACTER_CHARACTER_DATA_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_DATA_H_

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "db/character_repository.h"
#include "game/character/avatar_data.h"
#include "game/character/avatar_look.h"
#include "game/character/character_stat.h"
#include "game/character/inventory.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::game::character {

struct SkillRecord {
  int32_t skill_id = 0;
  int32_t level = 0;
  int32_t master_level = 0;
  int64_t date_expire = 0;
};

struct QuestRecord {
  uint16_t quest_id = 0;
  std::string value;
};

struct QuestComplete {
  uint16_t quest_id = 0;
  int64_t completed_at = 0;
};

struct QuestRecordEx {
  uint16_t quest_id = 0;
  std::string value;
};

// sub_6BF4B0 (Zero beta look): nSubFace / nSubHair without a ZeroInfo.
inline constexpr int32_t kZeroBetaDefaultFace = 21290;
inline constexpr int32_t kZeroBetaDefaultHair = 37623;

struct ZeroInfo {
  bool is_beta = false;
  uint32_t zero_link_cash_part = 0;
  int32_t sub_hp = 0;
  int32_t sub_mp = 0;
  uint8_t sub_skin = 0;
  int32_t sub_hair = kZeroBetaDefaultHair;
  int32_t sub_face = kZeroBetaDefaultFace;
  int32_t sub_max_hp = 0;
  int32_t sub_max_mp = 0;
  int32_t mix_base_hair_color = 0;
  int32_t mix_add_hair_color = 0;
  int32_t mix_hair_base_prob = 0;
};

struct Rank {
  int32_t tot_rank = 0;
  int32_t tot_rank_gap = 0;
  int32_t world_rank = 0;
  int32_t world_rank_gap = 0;

  [[nodiscard]] bool ranked() const { return tot_rank != 0 || world_rank != 0; }

  void Encode(net::OutPacket& packet) const;
};

class CharacterData {
 public:
  [[nodiscard]] static CharacterData FromRows(
      const db::Character& character, std::span<const db::Item> items,
      std::span<const db::SkillRecord> skill_records,
      std::span<const db::QuestRecord> quest_records,
      std::span<const db::QuestRecordEx> quest_records_ex,
      int64_t account_last_logout);

  [[nodiscard]] db::CharacterRows ToRows(uint64_t save_seq) const;

  [[nodiscard]] uint32_t id() const { return character_stat_.character_id; }
  [[nodiscard]] uint32_t account_id() const { return account_id_; }
  [[nodiscard]] uint8_t world_id() const { return world_id_; }
  [[nodiscard]] const CharacterStat& character_stat() const {
    return character_stat_;
  }
  [[nodiscard]] CharacterStat& mutable_character_stat() {
    return character_stat_;
  }
  [[nodiscard]] const Inventory& inventory(InventoryType type) const {
    return inventories_[static_cast<size_t>(type)];
  }
  [[nodiscard]] Inventory& mutable_inventory(InventoryType type) {
    return inventories_[static_cast<size_t>(type)];
  }
  [[nodiscard]] std::span<const SkillRecord> skill_records() const {
    return skill_records_;
  }
  [[nodiscard]] std::span<const QuestRecord> quest_records() const {
    return quest_records_;
  }
  [[nodiscard]] std::span<const QuestComplete> quest_complete() const {
    return quest_complete_;
  }
  [[nodiscard]] std::span<const QuestRecordEx> quest_records_ex() const {
    return quest_records_ex_;
  }
  [[nodiscard]] const ZeroInfo& zero_info() const { return zero_info_; }
  [[nodiscard]] const Rank& rank() const { return rank_; }
  [[nodiscard]] bool on_family() const { return on_family_; }
  [[nodiscard]] int64_t reserved_delete_at() const {
    return reserved_delete_at_;
  }
  [[nodiscard]] int64_t created_at() const { return created_at_; }
  [[nodiscard]] uint64_t save_seq() const { return save_seq_; }

  [[nodiscard]] const item::ItemSlot* GetItem(InventoryType type,
                                              int16_t position) const;
  [[nodiscard]] std::string_view GetQuestEx(uint16_t quest_id,
                                            std::string_view key) const;

  [[nodiscard]] AvatarLook MakeAvatarLook() const;
  [[nodiscard]] AvatarData MakeAvatarData() const;

 private:
  struct EquippedItem {
    int32_t item_id = 0;
    int32_t look_item_id = 0;
  };
  using BodyPartItems = std::array<EquippedItem, kBodyPartCount>;

  [[nodiscard]] EquippedItem Equipped(int16_t position) const;
  [[nodiscard]] BodyPartItems EquippedBodyParts(int16_t offset) const;
  [[nodiscard]] AvatarLook LoadLook(const BodyPartItems& cash,
                                    bool zero_beta) const;
  [[nodiscard]] AvatarLook LoadAlphaLook() const;
  [[nodiscard]] AvatarLook LoadZeroBetaLook() const;
  void ApplyBeastTamerLook(AvatarLook& look) const;
  void ApplyActivePets(AvatarLook& look) const;

  CharacterStat character_stat_;
  uint32_t account_id_ = 0;
  uint8_t world_id_ = 0;
  std::array<Inventory, kInventoryTypeCount> inventories_;
  std::vector<SkillRecord> skill_records_;
  std::vector<QuestRecord> quest_records_;
  std::vector<QuestComplete> quest_complete_;
  std::vector<QuestRecordEx> quest_records_ex_;
  ZeroInfo zero_info_;
  Rank rank_;
  bool on_family_ = false;
  int64_t reserved_delete_at_ = 0;
  int64_t created_at_ = 0;
  uint64_t save_seq_ = 0;
};

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_DATA_H_
