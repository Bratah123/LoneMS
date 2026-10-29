#include "net/packets/wvs_context/character_info_packet.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

#include "game/character/avatar_look.h"
#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/non_combat_stat.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"
#include "wz/quest_info.h"

namespace lonems::net::packets::character_info {

namespace {

namespace gc = game::character;
namespace gi = game::item;

// CWvsContext::OnCharacterInfo 0x17071B0: 0 is CUIUserInfo, 1 Star Planet
constexpr uint8_t kUserInfo = 0;
// CUIUserInfo::SetPetInfo 0x13CFD20 reads a pet while its leading u8 is set
constexpr uint8_t kPetFollows = 1;
constexpr uint8_t kPetListEnd = 0;
// CUIUserInfo::Draw 0x13CD230 prints m_sCommunity as is. "-" shows no guild
constexpr std::string_view kNoGuildName = "-";
// CUIUserInfo::Draw 0x13CD230 prints m_sAlliance as is. "-" shows none
constexpr std::string_view kNoAllianceName = "-";
// UI/UIWindow2.img/UserInfo/character/productSkill icons 9200-9204
constexpr std::array<int32_t, 5> kProductSkillRoots = {9200, 9201, 9202, 9203,
                                                       9204};
// A skill id is its skill root (job) times 10000
constexpr int32_t kSkillRootScale = 10000;
// CUIUserInfo_SetUnknown4980 0x13BF1D0 skips both when the first is 0
constexpr uint32_t kUnknownCharacterInfo4980 = 0;
constexpr uint32_t kUnknownCharacterInfo4984 = 0;
// g_anPetWearBodyPart 0x1DFE3C8, indexed by the pet slot
constexpr std::array<gi::BodyPart, gc::kAvatarPetCount> kPetWearBodyParts = {
    gi::BodyPart::kPetWear, gi::BodyPart::kPetWear2, gi::BodyPart::kPetWear3};

void EncodeMarriage(OutPacket& packet, const gc::CharacterData& character) {
  const auto& marriages = character.records().marriage_records;
  packet.Encode1(marriages.empty() ? 0 : 1);
  if (!marriages.empty()) {
    marriages.front().Encode(packet);
  }
}

// CUIUserInfo m_anProductSkill: the making skills the character has learned
void EncodeProductSkills(OutPacket& packet,
                         const gc::CharacterData& character) {
  std::array<uint16_t, kProductSkillRoots.size()> learned{};
  size_t count = 0;
  for (const int32_t root : kProductSkillRoots) {
    const bool has = std::ranges::any_of(
        character.skill_records(), [&](const gc::SkillRecord& skill) {
          return skill.skill_id == root * kSkillRootScale && skill.level > 0;
        });
    if (has) {
      learned[count++] = static_cast<uint16_t>(root);
    }
  }
  packet.Encode1(static_cast<uint8_t>(count));
  for (size_t i = 0; i < count; ++i) {
    packet.Encode2(learned[i]);
  }
}

// FindActivePetItemSlotPosition 0x5B5300: pet n has nActiveState n + 1
template <typename Visit>
void ForEachActivePet(const gc::CharacterData& character, const Visit& visit) {
  character.inventory(game::inventory::InventoryType::kCash)
      .ForEachItem([&](const game::inventory::InventoryItem& entry) {
        const auto* pet = std::get_if<gi::ItemSlotPet>(&entry.item);
        if (pet != nullptr && pet->active_state >= 1 &&
            pet->active_state <= gc::kAvatarPetCount) {
          visit(static_cast<size_t>(pet->active_state - 1), *pet);
        }
      });
}

// CUIUserInfo::SetPetInfo 0x13CFD20, nEquipItemID as CUser::GetPetWearID
void EncodePets(OutPacket& packet, const gc::CharacterData& character,
                const gc::AvatarLook& look) {
  ForEachActivePet(
      character, [&](const size_t slot, const gi::ItemSlotPet& pet) {
        const auto wear_part = static_cast<size_t>(kPetWearBodyParts[slot]);
        packet.Encode1(kPetFollows);
        packet.Encode4(static_cast<uint32_t>(slot));
        packet.Encode4(static_cast<uint32_t>(pet.base.item_id));
        packet.EncodeStr(pet.pet_name);
        packet.Encode1(pet.level);
        packet.Encode2(static_cast<uint16_t>(pet.tameness));
        packet.Encode1(pet.repleteness);
        packet.Encode2(pet.pet_skill);
        packet.Encode4(static_cast<uint32_t>(look.hair_equip[wear_part]));
        packet.Encode4(static_cast<uint32_t>(pet.pet_hue));
      });
  packet.Encode1(kPetListEnd);
}

[[nodiscard]] bool HasActivePet(const gc::CharacterData& character) {
  bool active = false;
  ForEachActivePet(character,
                   [&](size_t, const gi::ItemSlotPet&) { active = true; });
  return active;
}

// CUIUserInfo::SetWishItemInfo 0x13C37B0: u8 count of commodity SNs
void EncodeWishItems(OutPacket& packet, const gc::CharacterData& character) {
  const auto& wishes = character.records().wish_items;
  const size_t count = std::min(wishes.size(), gc::kWishListCount);
  packet.Encode1(static_cast<uint8_t>(count));
  for (size_t i = 0; i < count; ++i) {
    packet.Encode4(static_cast<uint32_t>(wishes[i].commodity_sn));
  }
}

// MedalAchievementInfo::Decode 0x13D0160 keeps GetQuestDisplayMedal quests
void EncodeMedalAchievementInfo(OutPacket& packet,
                                const gc::CharacterData& character) {
  const gi::ItemSlot* medal = character.GetItem(
      game::inventory::InventoryType::kEquip,
      static_cast<int16_t>(-static_cast<int16_t>(gi::BodyPart::kMedal)));
  packet.Encode4(
      static_cast<uint32_t>(medal != nullptr ? gi::Base(*medal).item_id : 0));
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  const auto is_medal_quest = [&](const gc::QuestComplete& quest) {
    return quests.HasViewMedalItem(quest.quest_id);
  };
  const auto count = static_cast<uint16_t>(
      std::ranges::count_if(character.quest_complete(), is_medal_quest));
  packet.Encode2(count);
  for (const gc::QuestComplete& quest : character.quest_complete()) {
    if (is_medal_quest(quest)) {
      packet.Encode2(quest.quest_id);
      packet.Encode8(static_cast<uint64_t>(
          util::UnixMillisToFileTime(quest.completed_at)));
    }
  }
}

// CUIUserInfo::SetPersonality 0x13BFEA0: trait levels, KMST m_nCharisma order
void EncodePersonality(OutPacket& packet, const gc::CharacterStat& stat) {
  for (const int32_t exp : {stat.charisma_exp, stat.insight_exp, stat.will_exp,
                            stat.craft_exp, stat.sense_exp, stat.charm_exp}) {
    packet.Encode1(static_cast<uint8_t>(gc::NonCombatStatLevelFromExp(exp)));
  }
}

// CUIUserInfo_SetChairItemInfo 0x13C38C0: every is_portable_chair_item owned
void EncodeChairs(OutPacket& packet, const gc::CharacterData& character) {
  uint32_t count = 0;
  const auto count_chairs = [&](const game::inventory::InventoryItem& entry) {
    count += gi::IsPortableChairItem(gi::Base(entry.item).item_id) ? 1 : 0;
  };
  const auto encode_chair = [&](const game::inventory::InventoryItem& entry) {
    const int32_t item_id = gi::Base(entry.item).item_id;
    if (gi::IsPortableChairItem(item_id)) {
      packet.Encode4(static_cast<uint32_t>(item_id));
    }
  };
  character.inventory(game::inventory::InventoryType::kInstall)
      .ForEachItem(count_chairs);
  character.inventory(game::inventory::InventoryType::kCash)
      .ForEachItem(count_chairs);
  packet.Encode4(count);
  character.inventory(game::inventory::InventoryType::kInstall)
      .ForEachItem(encode_chair);
  character.inventory(game::inventory::InventoryType::kCash)
      .ForEachItem(encode_chair);
}

}  // namespace

void CharacterInfoRequest::Decode(InPacket& packet) {
  update_time = packet.Decode4();
  character_id = packet.Decode4();
  forced_pet_index = static_cast<int8_t>(packet.Decode1());
  ui_state = packet.Decode1();
  photo_missing = packet.Decode1() != 0;
  star_planet_field = packet.Decode1() != 0;
  has_name = packet.Decode1() != 0;
  if (has_name) {
    name = packet.DecodeStr();
  }
}

OutPacket CharacterInfo(const gc::CharacterData& character,
                        const uint32_t account_id,
                        const std::string_view guild_name,
                        const std::string_view alliance_name,
                        const CharacterInfoRequest& request) {
  const gc::CharacterStat& stat = character.character_stat();
  const gc::AvatarLook look = character.MakeAvatarLook();
  OutPacket packet(opcode::Server::kCharacterInfo);
  packet.Encode4(stat.character_id);
  packet.Encode1(kUserInfo);
  packet.Encode1(stat.level);
  packet.Encode2(static_cast<uint16_t>(stat.job));
  packet.Encode2(static_cast<uint16_t>(stat.sub_job));
  packet.Encode1(stat.pvp_grade);
  packet.Encode4(static_cast<uint32_t>(stat.pop));
  EncodeMarriage(packet, character);
  EncodeProductSkills(packet, character);
  packet.EncodeStr(guild_name.empty() ? kNoGuildName : guild_name);
  packet.EncodeStr(alliance_name.empty() ? kNoAllianceName : alliance_name);
  packet.Encode1(static_cast<uint8_t>(request.forced_pet_index));
  packet.Encode1(request.ui_state);
  packet.Encode1(HasActivePet(character) ? 1 : 0);
  EncodePets(packet, character, look);
  EncodeWishItems(packet, character);
  EncodeMedalAchievementInfo(packet, character);
  EncodePersonality(packet, stat);
  packet.Encode4(account_id);
  character.ex().farm_user_info.Encode(packet);
  packet.Encode4(kUnknownCharacterInfo4980);
  packet.Encode4(kUnknownCharacterInfo4984);
  EncodeChairs(packet, character);
  return packet;
}

}  // namespace lonems::net::packets::character_info
