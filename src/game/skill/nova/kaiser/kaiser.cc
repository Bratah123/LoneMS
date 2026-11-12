#include "game/skill/nova/kaiser/kaiser.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/kaiser_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/quest/quest_demand.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using job::JobEvent;
using job::JobScope;
using stat::CharacterTemporaryStat;

// get_max_smash_stack 0xCE1E80 reads 60000219's level 1 s, u and v
constexpr SkillId kSmashStackSource = SkillId::kKaiserJrTransfiguration219;
constexpr int32_t kSmashStackSourceId = SkillIdValue(kSmashStackSource);
constexpr int32_t kSmashStackLevel = 1;
// UpdatePassiveSkillData 0x152C360 multiplies 60000219's psd by extra 0
constexpr size_t kSmashStackStageExtra = 0;

// The SkillValues of 60000219: the packed slots and relays, the last attack
constexpr size_t kSlotsIndex = 0;
constexpr size_t kCreditTimeIndex = 1;
constexpr size_t kCreditIndex = 2;
// A slot holds 1 + its index into kSmashStackSkills, 0 when empty
constexpr int64_t kSlotBits = 4;
constexpr int64_t kSlotMask = (int64_t{1} << kSlotBits) - 1;
// Above the slots: the wing and tail item the field last saw through LP 545
constexpr int64_t kRelayBits = 24;
constexpr int64_t kRelayMask = (int64_t{1} << kRelayBits) - 1;
constexpr int64_t kWingRelayShift = 16;
constexpr int64_t kTailRelayShift = kWingRelayShift + kRelayBits;
// The credit is (1 + skill index) << 8 | mobs hit
constexpr int64_t kCreditSkillShift = 8;
constexpr int64_t kCreditHitMask = (int64_t{1} << kCreditSkillShift) - 1;

// is_kaiser_smash_stack_skill 0x4A13B0
constexpr auto kSmashStackSkills = std::to_array<SkillId>({
    SkillId::kKaiserJrGigasWave,
    SkillId::kKaiser1FlameSurge,
    SkillId::kKaiser2TempestBlades,
    SkillId::kKaiser2ImpactWave,
    SkillId::kKaiser2PiercingBlaze,
    SkillId::kKaiser3StoneDragon1002,
    SkillId::kKaiser3WingBeat1100,
    SkillId::kKaiser3PressureChain1101,
    SkillId::kKaiser3WingBeat1113,
    SkillId::kKaiser4GigasWave,
    SkillId::kKaiser4DragonBarrage,
    SkillId::kKaiser4BladeBurst1104,
    SkillId::kKaiser4InfernoBreath1105,
});
static_assert(kSmashStackSkills.size() < kSlotMask);

struct TransformedSkill {
  SkillId transformed;
  // 0 where get_kaiser_parentskill_for_transformed_skill returns none
  int32_t parent;
};
// is_kaiser_transformed_skill 0xC6D170 and its parent 0xC6D1F0
constexpr auto kTransformedSkills = std::to_array<TransformedSkill>({
    {.transformed = SkillId::kKaiser3TempestBladesTransfiguration,
     .parent = SkillIdValue(SkillId::kKaiser2TempestBlades)},
    {.transformed = SkillId::kKaiser3DragonSlashTransfiguration,
     .parent = SkillIdValue(SkillId::kKaiser1DragonSlash1000)},
    {.transformed = SkillId::kKaiser3WingBeatTransfiguration,
     .parent = SkillIdValue(SkillId::kKaiser3WingBeat1100)},
    {.transformed = SkillId::kKaiser3TransfigurationTeleport, .parent = 0},
    {.transformed = SkillId::kKaiser3FlameSurge,
     .parent = SkillIdValue(SkillId::kKaiser1FlameSurge)},
    {.transformed = SkillId::kKaiser3ImpactWave,
     .parent = SkillIdValue(SkillId::kKaiser2ImpactWave)},
    {.transformed = SkillId::kKaiser3PiercingBlaze,
     .parent = SkillIdValue(SkillId::kKaiser2PiercingBlaze)},
    {.transformed = SkillId::kKaiser3WingBeat1218,
     .parent = SkillIdValue(SkillId::kKaiser3WingBeat1100)},
    {.transformed = SkillId::kKaiser3PressureChain1219,
     .parent = SkillIdValue(SkillId::kKaiser3PressureChain1101)},
    {.transformed = SkillId::kKaiser3StoneDragon1220,
     .parent = SkillIdValue(SkillId::kKaiser3StoneDragon1002)},
    {.transformed = SkillId::kKaiser4DragonSlashTransfiguration, .parent = 0},
    {.transformed = SkillId::kKaiser4GigasWaveTransfiguration,
     .parent = SkillIdValue(SkillId::kKaiser4GigasWave)},
    {.transformed = SkillId::kKaiser4DragonBarrageTransfiguration,
     .parent = SkillIdValue(SkillId::kKaiser4DragonBarrage)},
    {.transformed = SkillId::kKaiser4AdvancedTempestBladesTransfiguration,
     .parent = SkillIdValue(SkillId::kKaiser4AdvancedTempestBlades)},
    {.transformed = SkillId::kKaiser4NovaTemperance1220,
     .parent = SkillIdValue(SkillId::kKaiser4NovaTemperance1015)},
    {.transformed = SkillId::kKaiser4BladeBurst1221,
     .parent = SkillIdValue(SkillId::kKaiser4BladeBurst1104)},
    {.transformed = SkillId::kKaiser4InfernoBreath1222,
     .parent = SkillIdValue(SkillId::kKaiser4InfernoBreath1105)},
    {.transformed = SkillId::kKaiser4BladeBurstExplosion1223,
     .parent = SkillIdValue(SkillId::kKaiser4BladeBurstExplosion1116)},
});

// CMorphTemplate::IsKaiserDragon 0xB35310: the Morph.wz ids of the dragon
constexpr int32_t kKaiserDragonMorph3 = 1200;
constexpr int32_t kKaiserDragonMorph4 = 1201;

// The casts that turn into the dragon, each refused while morphed
constexpr auto kDragonFormSkills = std::to_array<SkillId>({
    SkillId::kKaiser3FinalForm,
    SkillId::kKaiser4FinalForm,
    SkillId::kKaiser4FinalTrance,
});

// The 6000 skills every Kaiser holds from its creation
constexpr auto kKaiserBeginnerSkills = std::to_array<SkillId>({
    SkillId::kKaiserJrRealignDefenderMode,
    SkillId::kKaiserJrRealignAttackerMode,
    SkillId::kKaiserJrVerticalGrapple,
    SkillId::kKaiserJrTransfiguration219,
});

// The QuestEx 12860 keys SendKaiserColorChangeItemUseRequest 0x16799D0 reads
constexpr std::string_view kHueExternKey = "extern";
constexpr std::string_view kHueInnerKey = "inner";
constexpr std::string_view kPremiumBlackKey = "primium";
constexpr std::string_view kPremiumBlackOn = "1";
// Erasing a QuestEx key writes it empty, which the client reads as 0
constexpr std::string_view kNoValue;
constexpr std::string_view kTutorialCommandKey = "command1";
constexpr std::string_view kTutorialMorphKey = "morph";
constexpr std::string_view kTutorialMorphDone = "1";

[[nodiscard]] bool IsAnySkill(const std::span<const SkillId> skills,
                              const int32_t skill_id) {
  return std::ranges::contains(skills, static_cast<SkillId>(skill_id));
}

[[nodiscard]] int32_t SmashStackSkillIndex(const int32_t skill_id) {
  const auto* found =
      std::ranges::find(kSmashStackSkills, static_cast<SkillId>(skill_id));
  return found == kSmashStackSkills.end()
             ? -1
             : static_cast<int32_t>(found - kSmashStackSkills.begin());
}

[[nodiscard]] int32_t ParseQuestExInt(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc{} ? value : 0;
}

[[nodiscard]] bool IsQuestStarted(const user::User& user,
                                  const uint16_t quest_id) {
  return quest::GetQuestState(user.character_data(), quest_id) ==
         quest::QuestState::kPerform;
}

[[nodiscard]] wz::SkillLevelData SmashStackThresholds(const user::User& user) {
  const stat::LearnedSkill source = user.GetLearnedSkill(kSmashStackSourceId);
  return source.entry != nullptr ? source.entry->GetLevelData(kSmashStackLevel)
                                 : wz::SkillLevelData{};
}

// The stage UpdatePassiveSkillData reads: 1 at s, 2 at u, 3 at v
[[nodiscard]] int32_t SmashStackStage(const wz::SkillLevelData& data,
                                      const int32_t gauge) {
  if (gauge >= data.v() && data.v() > 0) {
    return 3;
  }
  if (gauge >= data.u() && data.u() > 0) {
    return 2;
  }
  return gauge >= data.s() && data.s() > 0 ? 1 : 0;
}

// The skill whose normalGauge / commandGauge an attack of skill_id earns
[[nodiscard]] const wz::SkillEntry* GaugeSkill(const int32_t skill_id) {
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  const wz::SkillEntry* own = skills.GetSkill(skill_id);
  if (own != nullptr && (own->normal_gauge() > 0 || own->command_gauge() > 0)) {
    return own;
  }
  const int32_t parent = GetKaiserParentSkill(skill_id);
  return parent != 0 ? skills.GetSkill(parent) : own;
}

[[nodiscard]] int64_t SmashStackValue(const user::User& user,
                                      const size_t index) {
  return user.skill_values().Get(kSmashStackSourceId, index);
}

void StoreSmashStackValue(user::User& user, const size_t index,
                          const int64_t value) {
  std::ignore = user.SetSkillValue(kSmashStackSourceId, index, value);
}

// 60000219's kSlotsIndex value, unpacked
struct LinkSlots {
  // 1 + an index into kSmashStackSkills, 0 when empty
  std::array<int64_t, constants::kDragonLinkSlotCount> links{};
  // The wing and tail item the field last saw, by LP 545 or UserEnterField
  int64_t wing_relay = 0;
  int64_t tail_relay = 0;
};

[[nodiscard]] LinkSlots LoadLinkSlots(const user::User& user) {
  const int64_t packed = SmashStackValue(user, kSlotsIndex);
  LinkSlots slots;
  for (size_t slot = 0; slot < slots.links.size(); ++slot) {
    slots.links[slot] =
        (packed >> (kSlotBits * static_cast<int64_t>(slot))) & kSlotMask;
  }
  slots.wing_relay = (packed >> kWingRelayShift) & kRelayMask;
  slots.tail_relay = (packed >> kTailRelayShift) & kRelayMask;
  return slots;
}

void StoreLinkSlots(user::User& user, const LinkSlots& slots) {
  int64_t packed = 0;
  for (size_t slot = 0; slot < slots.links.size(); ++slot) {
    packed |= (slots.links[slot] & kSlotMask)
              << (kSlotBits * static_cast<int64_t>(slot));
  }
  packed |= (slots.wing_relay & kRelayMask) << kWingRelayShift;
  packed |= (slots.tail_relay & kRelayMask) << kTailRelayShift;
  StoreSmashStackValue(user, kSlotsIndex, packed);
}

[[nodiscard]] int32_t GetSlotSkill(const user::User& user, const size_t slot) {
  const auto index = static_cast<size_t>(LoadLinkSlots(user).links[slot]);
  return index == 0 || index > kSmashStackSkills.size()
             ? 0
             : SkillIdValue(kSmashStackSkills[index - 1]);
}

void SetSlotSkill(user::User& user, const size_t slot, const int32_t skill_id) {
  const int32_t index = SmashStackSkillIndex(skill_id);
  LinkSlots slots = LoadLinkSlots(user);
  slots.links[slot] = index >= 0 ? int64_t{index + 1} : 0;
  StoreLinkSlots(user, slots);
}

// The new field saw the gauge's look in UserEnterField, not the old relays
void ResetTransformItemRelays(user::User& user) {
  const KaiserLook look = GetKaiserLook(user);
  LinkSlots slots = LoadLinkSlots(user);
  if (slots.wing_relay == (int64_t{look.wing} & kRelayMask) &&
      slots.tail_relay == (int64_t{look.tail} & kRelayMask)) {
    return;
  }
  slots.wing_relay = look.wing;
  slots.tail_relay = look.tail;
  StoreLinkSlots(user, slots);
}

[[nodiscard]] bool IsInSlot(const user::User& user, const int32_t skill_id) {
  for (size_t slot = 0; slot < constants::kDragonLinkSlotCount; ++slot) {
    if (skill_id != 0 && GetSlotSkill(user, slot) == skill_id) {
      return true;
    }
  }
  return false;
}

[[nodiscard]] int64_t CountHitMobs(const combat::AttackResult& result) {
  return std::ranges::count_if(result.target_list(),
                               [](const combat::AttackTargetResult& target) {
                                 return target.damage > 0;
                               });
}

void RaiseDragonLinkPractice(user::User& user) {
  if (!IsQuestStarted(user, constants::kDragonLinkPracticeQuest)) {
    return;
  }
  const int32_t done = ParseQuestExInt(user.character_data().GetQuestEx(
      constants::kKaiserTutorialQuest, kTutorialCommandKey));
  if (done >= constants::kDragonLinkPracticeCommands) {
    return;
  }
  user.SetQuestEx(constants::kKaiserTutorialQuest, kTutorialCommandKey,
                  std::to_string(done + 1));
}

void MarkFullGauge(user::User& user, const int32_t gauge) {
  if (gauge < GetSmashStackMax(user) || gauge <= 0 ||
      !IsQuestStarted(user, constants::kFailedTransformationQuest) ||
      user.character_data().GetQuestEx(constants::kKaiserTutorialQuest,
                                       kTutorialMorphKey) ==
          kTutorialMorphDone) {
    return;
  }
  user.SetQuestEx(constants::kKaiserTutorialQuest, kTutorialMorphKey,
                  kTutorialMorphDone);
}

void AddSmashStack(user::User& user, const int64_t amount) {
  if (amount <= 0) {
    return;
  }
  const int64_t gauge = int64_t{GetSmashStack(user)} + amount;
  const int32_t next = static_cast<int32_t>(
      std::min<int64_t>(gauge, std::numeric_limits<int32_t>::max()));
  SetSmashStack(user, next);
  MarkFullGauge(user, GetSmashStack(user));
}

void OnGaugeAttack(user::User& user, const SkillEventData& event) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (attack.result == nullptr || attack.skill_id == 0 || user.dead() ||
      IsInKaiserDragonForm(user)) {
    return;
  }
  const int64_t hits = CountHitMobs(*attack.result);
  const wz::SkillEntry* gauge = GaugeSkill(attack.skill_id);
  if (hits == 0 || gauge == nullptr) {
    return;
  }
  AddSmashStack(user, int64_t{gauge->normal_gauge()} * hits);
  const int32_t index = SmashStackSkillIndex(gauge->skill_id());
  if (index < 0 || !IsInSlot(user, gauge->skill_id())) {
    StoreSmashStackValue(user, kCreditIndex, 0);
    return;
  }
  StoreSmashStackValue(user, kCreditTimeIndex, util::NowSteadyMillis());
  StoreSmashStackValue(user, kCreditIndex,
                       (int64_t{index + 1} << kCreditSkillShift) |
                           std::min<int64_t>(hits, kCreditHitMask));
}

void ResendSlots(user::User& user) {
  for (size_t slot = 0; slot < constants::kDragonLinkSlotCount; ++slot) {
    const int32_t skill_id = GetSlotSkill(user, slot);
    if (skill_id == 0) {
      continue;
    }
    if (!user.GetLearnedSkill(skill_id).learned()) {
      SetSlotSkill(user, slot, 0);
      continue;
    }
    user.socket().SendPacket(net::packets::user::DKTransformSkillSlotResult(
        static_cast<uint8_t>(slot), skill_id));
  }
}

void RefuseSlot(user::User& user, const std::string_view why) {
  util::LogDebug("[Kaiser] {} CP 464 refused: {}", user.character_id(), why);
  user.socket().SendPacket(net::packets::user::DKTransformSkillSlotRefused());
}

void SetSlot(user::User& user, const DKTransformSkillSlotRequest& request) {
  if (request.skill_id != 0 &&
      (!IsKaiserSmashStackSkill(request.skill_id) ||
       !user.GetLearnedSkill(request.skill_id).learned())) {
    RefuseSlot(user, "not a learned Dragon Link skill");
    return;
  }
  std::optional<size_t> moved_from;
  for (size_t slot = 0; slot < constants::kDragonLinkSlotCount; ++slot) {
    if (slot != request.slot && request.skill_id != 0 &&
        GetSlotSkill(user, slot) == request.skill_id) {
      moved_from = slot;
    }
  }
  SetSlotSkill(user, request.slot, request.skill_id);
  if (!moved_from) {
    user.socket().SendPacket(net::packets::user::DKTransformSkillSlotResult(
        request.slot, request.skill_id));
    return;
  }
  SetSlotSkill(user, *moved_from, 0);
  user.socket().SendPacket(net::packets::user::DKTransformSkillSlotResult(
      request.slot, request.skill_id, static_cast<uint8_t>(*moved_from), 0));
}

void SwapSlots(user::User& user, const DKTransformSkillSlotRequest& request) {
  if (request.source_slot >= constants::kDragonLinkSlotCount ||
      request.source_slot == request.slot ||
      GetSlotSkill(user, request.slot) != request.previous_skill_id ||
      GetSlotSkill(user, request.source_slot) != request.skill_id) {
    RefuseSlot(user, "a swap of slots that do not hold those skills");
    return;
  }
  SetSlotSkill(user, request.slot, request.skill_id);
  SetSlotSkill(user, request.source_slot, request.previous_skill_id);
  user.socket().SendPacket(net::packets::user::DKTransformSkillSlotResult(
      request.slot, request.skill_id, request.source_slot,
      request.previous_skill_id));
}

[[nodiscard]] bool IsLiveMob(const field::Field& field, const uint32_t mob_id) {
  const mob::Mob* mob = field.mob_pool().Find(mob_id);
  return mob != nullptr && !mob->dead();
}

void EndFlyingSwords(user::User& user) {
  if (user.temporary_stats().Get(CharacterTemporaryStat::kStopForceAtomInfo) !=
      nullptr) {
    user.ResetTemporaryStatByStat(CharacterTemporaryStat::kStopForceAtomInfo);
  }
}

// The blades' FORCE_ATOM_INFO speeds and the step between their starts
constexpr int32_t kFlyingSwordFirstImpact = 25;
constexpr int32_t kFlyingSwordSecondImpact = 30;
constexpr int32_t kFlyingSwordStartDelayStep = 10;

void ColorChangeRefused(user::User& user, const int32_t item_id,
                        const std::string_view why) {
  util::LogDebug("[Kaiser] {} CP 196 item {} refused: {}", user.character_id(),
                 item_id, why);
  user.ApplyInventoryChange({}, true);
}

[[nodiscard]] bool HasColor(const user::User& user) {
  const KaiserLook look = GetKaiserLook(user);
  return look.hue_extern != 0 || look.hue_inner != 0 || look.premium_black;
}

[[nodiscard]] std::optional<std::string_view> CheckColorChange(
    const user::User& user, const int32_t item_id) {
  if (!job::IsKaiserJob(JobOf(user))) {
    return "not a Kaiser";
  }
  const int32_t morph =
      user.temporary_stats().GetValue(CharacterTemporaryStat::kMorph);
  if (!IsKaiserDragonMorph(morph)) {
    return "not in dragon form";
  }
  if ((item_id == constants::kKaiserMainColorItem ||
       item_id == constants::kKaiserPremiumBlackItem) &&
      morph != kKaiserDragonMorph3) {
    return "the item needs the 3rd job form";
  }
  if (item_id == constants::kKaiserSubColorItem &&
      morph != kKaiserDragonMorph4) {
    return "the item needs the 4th job form";
  }
  if (item_id == constants::kKaiserColorRevertItem && !HasColor(user)) {
    return "no color to revert";
  }
  return std::nullopt;
}

void BroadcastLook(const user::User& user, const net::OutPacket& packet) {
  if (const field::Field* field = user.field()) {
    field->user_pool().Broadcast(packet, &user);
  }
}

void ApplyColor(user::User& user, const int32_t item_id) {
  util::Rng* rng = user.field() != nullptr ? user.field()->rng() : nullptr;
  const auto roll = [&] {
    return std::to_string(
        rng != nullptr
            ? rng->NextInt(constants::kKaiserHueMin, constants::kKaiserHueMax)
            : constants::kKaiserHueMin);
  };
  switch (item_id) {
    case constants::kKaiserMainColorItem:
      user.SetQuestEx(constants::kKaiserColorQuest, kHueExternKey, roll());
      break;
    case constants::kKaiserSubColorItem:
      user.SetQuestEx(constants::kKaiserColorQuest, kHueInnerKey, roll());
      break;
    case constants::kKaiserPremiumBlackItem:
      user.SetQuestEx(constants::kKaiserColorQuest, kPremiumBlackKey,
                      kPremiumBlackOn);
      break;
    default:
      user.SetQuestEx(constants::kKaiserColorQuest, kHueExternKey, kNoValue);
      user.SetQuestEx(constants::kKaiserColorQuest, kHueInnerKey, kNoValue);
      user.SetQuestEx(constants::kKaiserColorQuest, kPremiumBlackKey, kNoValue);
      break;
  }
}

// DoActiveSkill 0x154B2B0 ReshuffleSwitch n, the PSD gate reads only r
constexpr int32_t kReshuffleSwitchOn = 1;

void ToggleRealign(user::User& user, const wz::SkillEntry& skill,
                   const int32_t level) {
  const int32_t mode = user.temporary_stats().GetReason(
      CharacterTemporaryStat::kReshuffleSwitch);
  if (mode == skill.skill_id()) {
    user.ResetTemporaryStat(mode);
    return;
  }
  if (mode != 0) {
    user.ResetTemporaryStat(mode);
  }
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kReshuffleSwitch, kReshuffleSwitchOn, skill,
      level, stat::TemporaryStatClock::now());
  entry.duration_ms = 0;
  entry.expire = stat::TemporaryStatClock::time_point::max();
  user.SetTemporaryStat(std::span(&entry, 1));
}

bool IsUnchangeableShield(const int32_t item_id,
                          const character::Gender gender) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  return item != nullptr && item->unchangeable() != 0 &&
         inventory::IsCorrectBodyPart(
             item_id, std::to_underlying(item::BodyPart::kShield), gender,
             false);
}

// A dragon soul given before the server wore it, which the client never can
void WearBaggedDragonSoul(user::User& user) {
  const inventory::Inventory& equips =
      user.character_data().inventory(inventory::InventoryType::kEquip);
  if (equips.Find(static_cast<int16_t>(
          -std::to_underlying(item::BodyPart::kShield))) != nullptr) {
    return;
  }
  const auto gender = static_cast<character::Gender>(
      user.character_data().character_stat().gender);
  int32_t soul = 0;
  equips.ForEachItem([&](const inventory::InventoryItem& slot) {
    const int32_t item_id = item::Base(slot.item).item_id;
    if (soul == 0 && slot.position > 0 &&
        IsUnchangeableShield(item_id, gender)) {
      soul = item_id;
    }
  });
  if (soul != 0 && !user.WearEquip(soul)) {
    util::LogWarn("[Kaiser] {} could not wear {}", user.character_id(), soul);
  }
}

}  // namespace

bool IsKaiserSmashStackSkill(const int32_t skill_id) {
  return IsAnySkill(kSmashStackSkills, skill_id);
}

bool IsKaiserTransformedSkill(const int32_t skill_id) {
  return std::ranges::contains(kTransformedSkills,
                               static_cast<SkillId>(skill_id),
                               &TransformedSkill::transformed);
}

int32_t GetKaiserParentSkill(const int32_t skill_id) {
  const auto* found =
      std::ranges::find(kTransformedSkills, static_cast<SkillId>(skill_id),
                        &TransformedSkill::transformed);
  return found == kTransformedSkills.end() ? 0 : found->parent;
}

bool IsKaiserFlyingSwordSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kKaiser2TempestBlades) ||
         skill_id ==
             SkillIdValue(SkillId::kKaiser3TempestBladesTransfiguration) ||
         skill_id == SkillIdValue(SkillId::kKaiser4AdvancedTempestBlades) ||
         skill_id == SkillIdValue(
                         SkillId::kKaiser4AdvancedTempestBladesTransfiguration);
}

bool IsKaiserDragonMorph(const int32_t morph) {
  return morph == kKaiserDragonMorph3 || morph == kKaiserDragonMorph4;
}

bool IsInKaiserDragonForm(const user::User& user) {
  return IsKaiserDragonMorph(
      user.temporary_stats().GetValue(CharacterTemporaryStat::kMorph));
}

int32_t GetSmashStack(const user::User& user) {
  return std::max(
      user.temporary_stats().GetValue(CharacterTemporaryStat::kSmashStack), 0);
}

int32_t GetSmashStackMax(const user::User& user) {
  const int32_t job = JobOf(user);
  if (!job::IsKaiserJob(job) || job == job::JobId(job::Job::kKaiserJr) ||
      !user.GetLearnedSkill(kSmashStackSourceId).learned()) {
    return 0;
  }
  const wz::SkillLevelData data = SmashStackThresholds(user);
  if (job == job::JobId(job::Job::kKaiser1)) {
    return data.s();
  }
  if (job == job::JobId(job::Job::kKaiser2)) {
    return data.u();
  }
  return data.v();
}

void SetSmashStack(user::User& user, const int32_t gauge) {
  const stat::LearnedSkill source = user.GetLearnedSkill(kSmashStackSourceId);
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kSmashStack);
  const int32_t value = std::clamp(gauge, 0, GetSmashStackMax(user));
  if (value == 0 || !source.learned()) {
    if (held != nullptr) {
      user.ResetTemporaryStatByStat(CharacterTemporaryStat::kSmashStack);
    }
    return;
  }
  if (held != nullptr && held->value == value) {
    return;
  }
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kSmashStack, value, *source.entry, source.level,
      stat::TemporaryStatClock::now());
  entry.duration_ms = 0;
  entry.expire = stat::TemporaryStatClock::time_point::max();
  entry.extra[kSmashStackStageExtra] =
      SmashStackStage(SmashStackThresholds(user), value);
  user.SetTemporaryStat(std::span(&entry, 1));
}

std::optional<std::string_view> CheckKaiserFinalForm(const user::User& user) {
  const int32_t full = GetSmashStackMax(user);
  if (full <= 0 || GetSmashStack(user) < full) {
    return "the Morph Gauge is not full";
  }
  if (GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) !=
      item::WeaponType::kThSword) {
    return "no two-handed sword";
  }
  return std::nullopt;
}

void ApplyKaiserDragonForm(user::User& user, const wz::SkillEntry& skill,
                           const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kMorph, data.morph(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kCriticalBuff, data.cr(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSpeed, data.speed(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.prop(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
  SetSmashStack(user, 0);
  StoreSmashStackValue(user, kCreditIndex, 0);
}

void SlowKaiserTargets(const user::User& user,
                       const combat::AttackResult& result,
                       const int32_t skill_id, const int32_t value,
                       const int32_t seconds, const int32_t prop,
                       const bool bosses) {
  if (value == 0 || seconds <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry slow{
      .stat = mob::MobStatFlag::kSpeed,
      .value = value,
      .reason = skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(seconds)};
  SetHitMobStatus(user, result, std::span(&slow, 1), prop, bosses);
}

void StunKaiserTargets(const user::User& user,
                       const combat::AttackResult& result,
                       const int32_t skill_id, const int32_t seconds,
                       const int32_t prop) {
  if (seconds <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(seconds)};
  SetHitMobStatus(user, result, std::span(&stun, 1), prop, false);
}

KaiserLook GetKaiserLook(const user::User& user) {
  KaiserLook look;
  if (!job::IsKaiserJob(JobOf(user))) {
    return look;
  }
  const game::character::CharacterData& character = user.character_data();
  look.hue_extern = ParseQuestExInt(
      character.GetQuestEx(constants::kKaiserColorQuest, kHueExternKey));
  look.hue_inner = ParseQuestExInt(
      character.GetQuestEx(constants::kKaiserColorQuest, kHueInnerKey));
  look.premium_black =
      ParseQuestExInt(character.GetQuestEx(constants::kKaiserColorQuest,
                                           kPremiumBlackKey)) != 0;
  const wz::SkillLevelData data = SmashStackThresholds(user);
  const int32_t gauge = GetSmashStack(user);
  if (data.u() > 0 && gauge >= data.u()) {
    look.wing = constants::kKaiserWingItemStage2;
    look.tail = constants::kKaiserTailItemStage2;
  } else if (data.s() > 0 && gauge >= data.s()) {
    look.wing = constants::kKaiserWingItemStage1;
    look.tail = constants::kKaiserTailItemStage1;
  }
  return look;
}

void OnSetSmashCount(user::User& user) {
  const int64_t credit = SmashStackValue(user, kCreditIndex);
  const int64_t hits = credit & kCreditHitMask;
  const int64_t index = (credit >> kCreditSkillShift) - 1;
  if (user.field() == nullptr || user.dead() || IsInKaiserDragonForm(user) ||
      hits <= 0 || index < 0 ||
      std::cmp_greater_equal(index, kSmashStackSkills.size()) ||
      util::NowSteadyMillis() - SmashStackValue(user, kCreditTimeIndex) >
          constants::kSmashCountWindow.count()) {
    return;
  }
  StoreSmashStackValue(user, kCreditIndex, 0);
  const wz::SkillEntry* gauge = wz::SkillInfo::Get().GetSkill(
      SkillIdValue(kSmashStackSkills[static_cast<size_t>(index)]));
  if (gauge == nullptr) {
    return;
  }
  AddSmashStack(user, int64_t{std::max(
                          gauge->command_gauge() - gauge->normal_gauge(), 0)} *
                          hits);
  RaiseDragonLinkPractice(user);
}

void OnDKTransformSkillSlotRequest(user::User& user,
                                   const DKTransformSkillSlotRequest& request) {
  if (!job::IsKaiserJob(JobOf(user)) ||
      !user.GetLearnedSkill(kSmashStackSourceId).learned()) {
    RefuseSlot(user, "no Transfiguration");
    return;
  }
  if (request.slot >= constants::kDragonLinkSlotCount) {
    RefuseSlot(user, "slot out of range");
    return;
  }
  switch (request.mode) {
    case DKTransformSkillSlotMode::kSet:
      SetSlot(user, request);
      return;
    case DKTransformSkillSlotMode::kSwap:
      SwapSlots(user, request);
      return;
  }
  RefuseSlot(user, "unknown mode");
}

void OnFlyingSwordStart(user::User& user,
                        const std::span<const uint32_t> mob_ids) {
  field::Field* field = user.field();
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kStopForceAtomInfo);
  if (field == nullptr || held == nullptr || user.dead() ||
      !IsKaiserFlyingSwordSkill(held->reason)) {
    EndFlyingSwords(user);
    return;
  }
  const int32_t skill_id = held->reason;
  const stat::LearnedSkill blades = user.GetLearnedSkill(skill_id);
  const stat::StopForceAtom atom = user.temporary_stats().stop_force_atom();
  if (!blades.learned()) {
    EndFlyingSwords(user);
    return;
  }
  const wz::SkillLevelData data = blades.data();
  const size_t cap =
      std::min(static_cast<size_t>(std::max(data.mob_count(), 1)),
               constants::kMaxFlyingSwordTargets);
  std::array<uint32_t, constants::kMaxFlyingSwordTargets> targets{};
  size_t count = 0;
  for (const uint32_t mob_id : mob_ids) {
    if (count >= cap) {
      break;
    }
    if (IsLiveMob(*field, mob_id) &&
        !std::ranges::contains(std::span(targets).first(count), mob_id)) {
      targets[count++] = mob_id;
    }
  }
  if (count == 0) {
    EndFlyingSwords(user);
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int32_t blade_count = std::max(atom.count, 0);
  for (int32_t blade = 0; blade < blade_count; ++blade) {
    const size_t target_index = static_cast<size_t>(blade) % count;
    combat::ForceAtomInfo info;
    info.inc = atom.idx;
    info.first_impact = kFlyingSwordFirstImpact;
    info.second_impact = kFlyingSwordSecondImpact;
    info.start_delay = kFlyingSwordStartDelayStep * blade;
    user.IssueForceAtom(skill_id, combat::ForceAtomType::kFlyingSword,
                        targets[target_index], info, now);
  }
  EndFlyingSwords(user);
}

bool OnKaiserTransformItemChange(user::User& user,
                                 const KaiserTransformItemKind kind,
                                 const int32_t item_id) {
  if (!job::IsKaiserJob(JobOf(user))) {
    return false;
  }
  const KaiserLook look = GetKaiserLook(user);
  const bool wing = kind == KaiserTransformItemKind::kWing;
  LinkSlots slots = LoadLinkSlots(user);
  int64_t& relay = wing ? slots.wing_relay : slots.tail_relay;
  if (item_id != (wing ? look.wing : look.tail) || relay == item_id) {
    return false;
  }
  relay = item_id;
  StoreLinkSlots(user, slots);
  return true;
}

void OnKaiserColorChangeItemUse(user::User& user, const int16_t position,
                                const int32_t item_id) {
  if (item_id != constants::kKaiserMainColorItem &&
      item_id != constants::kKaiserSubColorItem &&
      item_id != constants::kKaiserPremiumBlackItem &&
      item_id != constants::kKaiserColorRevertItem) {
    ColorChangeRefused(user, item_id, "not a color item");
    return;
  }
  if (user.dead()) {
    ColorChangeRefused(user, item_id, "dead");
    return;
  }
  if (const std::optional<std::string_view> refused =
          CheckColorChange(user, item_id)) {
    ColorChangeRefused(user, item_id, *refused);
    return;
  }
  const auto change = inventory::PlanUse(
      user.character_data(), inventory::InventoryType::kConsume, position,
      item_id, 1, util::NowUnixMillis());
  if (!change) {
    ColorChangeRefused(user, item_id, "no such item at the position");
    return;
  }
  user.ApplyInventoryChange(*change, true);
  ApplyColor(user, item_id);
  BroadcastLook(user,
                net::packets::user_pool::UserKaiserColorOrMorphChange(user));
}

LONEMS_SKILL_EVENT(kSmashStackSource, SkillEvent::kAttackResolved) {
  if (level > 0) {
    OnGaugeAttack(user, event);
  }
}

LONEMS_SKILL_EVENT(kSmashStackSource, SkillEvent::kEnterField) {
  ResetTransformItemRelays(user);
  if (level > 0) {
    ResendSlots(user);
  }
}

// DoActiveSkill 0x154B2B0 refuses a transformed id out of dragon form
LONEMS_JOB_SKILL_GATE(JobScope::Predicate(job::IsKaiserJob)) {
  const bool form = IsInKaiserDragonForm(user);
  if (IsKaiserTransformedSkill(skill_id) && !form) {
    return "a transformed skill out of dragon form";
  }
  if (form && IsAnySkill(kDragonFormSkills, skill_id)) {
    return "already in dragon form";
  }
  return std::nullopt;
}

// 6000.img's Realign, Grapple and Transfiguration, and the dragon soul
LONEMS_JOB_EVENT(JobScope::Predicate(job::IsKaiserJob), JobEvent::kEnterField) {
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (const SkillId id : kKaiserBeginnerSkills) {
    const wz::SkillEntry* entry = skills.GetSkill(SkillIdValue(id));
    if (entry == nullptr || entry->max_level() <= 0 ||
        user.character_data().GetSkillRecord(SkillIdValue(id)) != nullptr) {
      continue;
    }
    std::ignore =
        user.TeachSkill(SkillIdValue(id), entry->max_level(), std::nullopt);
  }
  WearBaggedDragonSoul(user);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiserJrRealignDefenderMode) {
  ToggleRealign(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiserJrRealignAttackerMode) {
  ToggleRealign(user, skill, level);
}

// The former Kaiser's Gigas Wave: Slow x on every target, bosses too
LONEMS_ATTACK_HANDLER(SkillId::kKaiserJrGigasWave) {
  SlowKaiserTargets(user, result, request.skill_id, skill.x(), skill.time(),
                    kSkillPropAlways, true);
}

}  // namespace lonems::game::skill
