#ifndef LONEMS_GAME_QUEST_QUEST_ACT_H_
#define LONEMS_GAME_QUEST_QUEST_ACT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/inventory/inventory_change.h"
#include "wz/quest_info.h"

namespace lonems::game::quest {

// Each maps to one CUserLocal::OnQuestResult 0x14C83C0 failure
enum class QuestActError : uint8_t {
  kUnknown,
  kInventoryFull,
  kMeso,
  kOverflowMeso,
  kOnlyItem,
  kUnsupported,
};

// get_job_bitflag 0xBE4330: the Act.img item job / jobEx mask of a job
[[nodiscard]] int64_t GetJobBitflag(int32_t job);

// CQuest::LoadReward 0xBE5A90 job and gender filter of a reward item
[[nodiscard]] bool IsActItemForCharacter(const wz::QuestActItem& item,
                                         int32_t job, uint8_t gender);

using QuestActItemDelta = inventory::ItemDelta;

// The most act skills one plan applies
inline constexpr size_t kMaxQuestActSkills = 16;

struct QuestActPlan {
  int64_t exp = 0;
  int64_t money = 0;
  int32_t pop = 0;
  int32_t sp = 0;
  character::NonCombatStatExp trait_exp{};
  inventory::InventoryChange inventory;
  std::array<QuestActItemDelta, inventory::kMaxPlanRequests * 2> item_deltas{};
  size_t item_delta_count = 0;
  std::array<character::SkillRecord, kMaxQuestActSkills> skills{};
  size_t skill_count = 0;
  std::span<const wz::QuestActSetEx> set_ex;
  std::span<const wz::QuestRecord> quests;
  uint16_t info_quest = 0;
  std::string_view info;
  bool has_info = false;
  uint16_t next_quest = 0;
  int32_t transfer_field = 0;
  std::string_view portal_name;
  int32_t buff_item_id = 0;

  [[nodiscard]] std::span<const QuestActItemDelta> deltas() const {
    return std::span(item_deltas).first(item_delta_count);
  }
  [[nodiscard]] std::span<const character::SkillRecord> skill_records() const {
    return std::span(skills).first(skill_count);
  }
};

struct QuestActSupplement {
  int64_t exp = 0;
  bool hand_in_demand_items = false;
};

struct PlanActInput {
  const wz::QuestTemplate& quest;
  const wz::QuestAct& act;
  const character::CharacterData& character;
  // CP 253 mode 2 last u32: the chosen prop -1 item, in list order
  int32_t selection = -1;
  // Picks among prop > 0 items, from 0 to the summed prop weight - 1
  uint32_t random = 0;
  size_t sns_available = 0;
  int64_t now = 0;
  bool skip_unsupported_keys = false;
  QuestActSupplement supplement{};
};

// Plans the whole act, or fails without touching anything
[[nodiscard]] std::expected<QuestActPlan, QuestActError> PlanAct(
    const PlanActInput& input);

// Takes back the start act items. Refused when a restart would gain anything
[[nodiscard]] std::expected<inventory::InventoryChange, QuestActError>
PlanResign(const wz::QuestTemplate& quest,
           const character::CharacterData& character);

// Act.img keys PlanAct applies. Any other key refuses the act
[[nodiscard]] bool IsActSupported(const wz::QuestAct& act);
[[nodiscard]] std::span<const std::string_view> SupportedActKeys();

[[nodiscard]] uint32_t QuestRandom();

}  // namespace lonems::game::quest

#endif  // LONEMS_GAME_QUEST_QUEST_ACT_H_
