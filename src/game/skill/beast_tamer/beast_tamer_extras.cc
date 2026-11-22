#include "game/skill/beast_tamer/beast_tamer_extras.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/quest/quest_demand.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/beast_tamer_packet.h"
#include "net/packets/user/level_up_present_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/look/user_look.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/game_data.h"
#include "wz/level_up_incentive_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::skill {

namespace {

using character::LevelUpPresentCoin;
using character::LevelUpPresentGift;
using net::packets::user::BeastTamerEarTailPart;

// SendActiveEffectItemChange 0x16FFBA0 sends CP 925 for id / 1000 == 5012
constexpr int32_t kBeastTamerTransparentEars = 5012000;
// 0x16FFBA0 CP 925 id, String.wz "Beast Tamer Transparent Tail"
constexpr int32_t kBeastTamerTransparentTail = 5012001;

// Skill.wz/<id / 10000>.img/skill/<id> holds a 9 digit skill
constexpr int32_t kGrowthSpurtSkillImageDivisor = 10000;
// growthInfo/level holds rows 0-30, a few spare for a longer table
constexpr size_t kMaxGrowthSpurtRows = 32;
// Growth Spurt's text: obtained at level 60, which is its level 1
constexpr int64_t kGrowthSpurtFirstLevel = 1;
// QR 59341 of a level just reached holds no EXP yet
constexpr int64_t kGrowthSpurtNoExp = 0;
// An int64 as a decimal string, sign included
constexpr size_t kGrowthSpurtValueChars = 20;

// Quest.wz 59006 Becoming a Hero..., the tutorial's AP lesson
constexpr uint16_t kBecomingHeroQuestId = 59006;
// The 59006 Check.img end infoex key and value, AP spent
constexpr std::string_view kBecomingHeroKey = "ap";
constexpr std::string_view kBecomingHeroDone = "1";
// Quest.wz 59330-59333 autoStart on one QuestEx 59334 key = 1 each
constexpr uint16_t kChannelingMedalQuestId = 59334;
// The 59330-59333 Check.img infoex value
constexpr std::string_view kChannelingMedalEarned = "1";
// Quest.wz 59330-59333 infoex keys, in mode order from kBear
constexpr auto kChannelingMedalKeys = std::to_array<std::string_view>({
    "bear",
    "tiger",
    "hawk",
    "cat",
});

bool IsGuardianBlessingsJob(const int32_t job) {
  return job::IsBeastTamerJob(job);
}

template <typename Record>
Record* FindPresentRecord(std::vector<Record>& records, const uint16_t step) {
  const auto found = std::ranges::find(records, step, &Record::key);
  return found != records.end() ? &*found : nullptr;
}

template <typename Record>
Record& UpsertPresentRecord(std::vector<Record>& records, const uint16_t step) {
  if (Record* found = FindPresentRecord(records, step)) {
    return *found;
  }
  return records.emplace_back(Record{.key = step, .value = 0});
}

void RefuseLevelUpPresent(const user::User& user, const uint16_t step,
                          const std::string_view reason) {
  util::LogInfo("[BeastTamer] {} CP 924 step {} refused: {}",
                user.character_id(), step, reason);
  user.socket().SendPacket(net::packets::user::LevelUpPresentReset());
}

const wz::LevelUpIncentiveGift* RollLevelUpPresent(
    const std::span<const wz::LevelUpIncentiveGift> gifts,
    const int32_t total_prob, util::Rng& rng) {
  int32_t roll = rng.NextInt(1, total_prob);
  for (const wz::LevelUpIncentiveGift& gift : gifts) {
    roll -= gift.prob;
    if (roll <= 0) {
      return &gift;
    }
  }
  return nullptr;
}

bool IsEarTailQuestExSet(const std::string_view value) {
  int32_t number = 0;
  std::from_chars(value.data(), value.data() + value.size(), number);
  return number != 0;
}

// SKILLGROWTHINFO_Load 0x8ED420: 110000513's Skill.wz growthInfo, read once
struct GrowthSpurtInfo {
  uint16_t level_quest = 0;
  uint16_t exp_quest = 0;
  uint16_t skill_level_up_quest = 0;
  uint16_t char_level_up_quest = 0;
  int32_t max_level = 0;
  int64_t bonus_duration_ms = 0;
  std::array<int64_t, kMaxGrowthSpurtRows> max_exp{};

  [[nodiscard]] bool valid() const {
    return level_quest != 0 && exp_quest != 0 && skill_level_up_quest != 0 &&
           char_level_up_quest != 0 && max_level > 0;
  }
  // The EXP that leaves the level, 0 when no row holds it
  [[nodiscard]] int64_t MaxExpOf(const int64_t level) const {
    return level >= 0 && std::cmp_less(level, max_exp.size())
               ? max_exp[static_cast<size_t>(level)]
               : 0;
  }
};

uint16_t GrowthSpurtQuest(const wz::WzProperty node,
                          const std::string_view key) {
  const int32_t value = node.GetInt(key, 0);
  return std::in_range<uint16_t>(value) ? static_cast<uint16_t>(value) : 0;
}

GrowthSpurtInfo LoadGrowthSpurtInfo() {
  GrowthSpurtInfo info;
  constexpr int32_t kGrowthSpurtSkillId =
      SkillIdValue(SkillId::kBeastTamerJrGrowthSpurt);
  const wz::SkillEntry* entry =
      wz::SkillInfo::Get().GetSkill(kGrowthSpurtSkillId);
  const wz::WzPackage* skill_wz = wz::GameData::Get().package("Skill.wz");
  if (entry == nullptr || skill_wz == nullptr) {
    return info;
  }
  const wz::WzProperty image = skill_wz->root()[std::format(
      "{}.img", kGrowthSpurtSkillId / kGrowthSpurtSkillImageDivisor)];
  const wz::WzProperty growth =
      image["skill"][std::format("{}", kGrowthSpurtSkillId)]["growthInfo"];
  const wz::WzProperty bonus = growth["bonusExpInfo"];
  info.level_quest = entry->growth_level_quest();
  info.exp_quest = GrowthSpurtQuest(growth, "questRecordID_Exp");
  info.skill_level_up_quest =
      GrowthSpurtQuest(bonus, "questRecordID_SkillLevelUp");
  info.char_level_up_quest =
      GrowthSpurtQuest(bonus, "questRecordID_CharLevelUp");
  info.bonus_duration_ms =
      static_cast<int64_t>(std::max(0, bonus.GetInt("durationTimeMinute", 0))) *
      util::kMillisPerMinute;
  info.max_level = entry->max_level();
  for (const wz::WzProperty row : growth["level"]) {
    const std::optional<int32_t> index = util::ParseInt32(row.name());
    if (index && *index >= 0 && std::cmp_less(*index, info.max_exp.size())) {
      info.max_exp[static_cast<size_t>(*index)] =
          std::max(0, row.GetInt("maxExp", 0));
    }
  }
  if (!info.valid()) {
    util::LogWarn("[BeastTamer] Skill.wz {} has no complete growthInfo",
                  kGrowthSpurtSkillId);
  }
  return info;
}

const GrowthSpurtInfo& GetGrowthSpurtInfo() {
  static const GrowthSpurtInfo info = LoadGrowthSpurtInfo();
  return info;
}

int64_t ReadGrowthSpurtValue(const user::User& user, const uint16_t quest) {
  return util::ParseInt64(user.character_data().GetQuest(quest)).value_or(0);
}

void WriteGrowthSpurtValue(user::User& user, const uint16_t quest,
                           const int64_t value) {
  std::array<char, kGrowthSpurtValueChars> text{};
  const auto [end, error] =
      std::to_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc()) {
    return;
  }
  user.quests().SetQuestRecord(quest, std::string_view(text.data(), end));
}

// LP 49 with no record runs UpdatePassiveSkillData 0x152C360 and ValidateStat
void RefreshGrowthSpurtStats(user::User& user) {
  user.stat().RecalcStats();
  if (const uint64_t clamped = user.stat().ClampHpMpToMax(); clamped != 0) {
    user.stat().SendStatChanged(clamped);
  }
  user.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user.character_data(), {}, false, false));
}

// False below level 60. QR 59340 is seeded once, never reset
bool StartGrowthSpurt(user::User& user, const GrowthSpurtInfo& info) {
  if (!info.valid() || user.character_data().character_stat().level <
                           constants::kGrowthSpurtStartLevel) {
    return false;
  }
  if (!user.character_data().GetQuest(info.level_quest).empty()) {
    return true;
  }
  WriteGrowthSpurtValue(user, info.level_quest, kGrowthSpurtFirstLevel);
  WriteGrowthSpurtValue(user, info.exp_quest, kGrowthSpurtNoExp);
  RefreshGrowthSpurtStats(user);
  return true;
}

void GainGrowthSpurtExp(user::User& user, const job::ExpGainedEvent& gained) {
  const GrowthSpurtInfo& info = GetGrowthSpurtInfo();
  if (gained.amount <= 0 || !StartGrowthSpurt(user, info)) {
    return;
  }
  const int64_t old_level = ReadGrowthSpurtValue(user, info.level_quest);
  if (old_level < kGrowthSpurtFirstLevel || old_level >= info.max_level) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const bool bonus =
      ReadGrowthSpurtValue(user, info.skill_level_up_quest) > now ||
      ReadGrowthSpurtValue(user, info.char_level_up_quest) > now;
  const int64_t rate = bonus ? constants::kGrowthSpurtBonusRate : 1;
  const int64_t gain =
      std::min(gained.amount, std::numeric_limits<int64_t>::max() / rate) *
      rate;
  int64_t exp = ReadGrowthSpurtValue(user, info.exp_quest);
  exp = exp <= std::numeric_limits<int64_t>::max() - gain
            ? std::max<int64_t>(0, exp) + gain
            : std::numeric_limits<int64_t>::max();
  int64_t level = old_level;
  while (level < info.max_level) {
    const int64_t next = info.MaxExpOf(level);
    if (next <= 0 || exp < next) {
      break;
    }
    exp -= next;
    ++level;
  }
  if (level >= info.max_level) {
    exp = kGrowthSpurtNoExp;
  }
  WriteGrowthSpurtValue(user, info.exp_quest, exp);
  const int64_t window_end = now + info.bonus_duration_ms;
  if (gained.levels_gained > 0) {
    WriteGrowthSpurtValue(user, info.char_level_up_quest, window_end);
  }
  if (level == old_level) {
    return;
  }
  WriteGrowthSpurtValue(user, info.level_quest, level);
  WriteGrowthSpurtValue(user, info.skill_level_up_quest, window_end);
  util::LogInfo("[BeastTamer] {} Growth Spurt level {} -> {}",
                user.character_id(), old_level, level);
  RefreshGrowthSpurtStats(user);
}

}  // namespace

bool IsLevelUpIncentiveJob(const int32_t job) {
  return wz::LevelUpIncentiveInfo::Get().IsTargetJob(job);
}

void ClaimLevelUpPresent(user::User& user, const uint16_t step) {
  const wz::LevelUpIncentiveInfo& info = wz::LevelUpIncentiveInfo::Get();
  const wz::LevelUpIncentiveStep* entry = info.GetStep(step);
  if (entry == nullptr || entry->total_prob <= 0) {
    RefuseLevelUpPresent(user, step, "no such step");
    return;
  }
  character::CharacterRecords& records =
      user.mutable_character_data().mutable_records();
  const LevelUpPresentCoin* coin =
      FindPresentRecord(records.level_up_present_coins, step);
  if (coin == nullptr || coin->value == 0) {
    RefuseLevelUpPresent(user, step, "no coin");
    return;
  }
  const field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    RefuseLevelUpPresent(user, step, "not in a field");
    return;
  }
  const wz::LevelUpIncentiveGift* gift = RollLevelUpPresent(
      info.GetGifts(*entry), entry->total_prob, *field->rng());
  if (gift == nullptr) {
    RefuseLevelUpPresent(user, step, "empty pool");
    return;
  }
  const int64_t expire =
      gift->period > 0
          ? util::NowUnixMillis() +
                (static_cast<int64_t>(gift->period) * util::kMillisPerMinute)
          : 0;
  inventory::PlanBuilder builder(user.character_data());
  builder.Add(gift->item_id, gift->count, expire);
  const auto change = builder.Finish(user.inventory().available_item_sns());
  if (!change) {
    util::LogInfo("[BeastTamer] {} gift {} x{} inventory error {}",
                  user.character_id(), gift->item_id, gift->count,
                  std::to_underlying(change.error()));
    RefuseLevelUpPresent(user, step, "gift does not fit");
    return;
  }
  user.inventory().ApplyInventoryChange(*change, false);
  LevelUpPresentCoin& spent =
      UpsertPresentRecord(records.level_up_present_coins, step);
  --spent.value;
  LevelUpPresentGift& given =
      UpsertPresentRecord(records.level_up_present_gifts, step);
  given.value = static_cast<uint32_t>(gift->item_id);
  user.MarkDirty();
  util::LogInfo("[BeastTamer] {} step {} gift {} x{}, {} coins left",
                user.character_id(), step, gift->item_id, gift->count,
                spent.value);
  user.socket().SendPacket(
      net::packets::user::LevelUpPresentGiftResult(spent, given));
}

void ToggleBeastTamerEarTail(user::User& user, const int32_t item_id,
                             const std::chrono::steady_clock::time_point now) {
  if (item_id != kBeastTamerTransparentEars &&
      item_id != kBeastTamerTransparentTail) {
    util::LogWarn("[BeastTamer] {} CP 925 item {} is no ear or tail toggle",
                  user.character_id(), item_id);
    return;
  }
  if (inventory::GetItemCount(user.character_data(), item_id) <= 0) {
    util::LogInfo("[BeastTamer] {} CP 925 item {} not owned",
                  user.character_id(), item_id);
    return;
  }
  if (user.buffs().temporary_stats().GetValue(
          stat::CharacterTemporaryStat::kMorph) != 0) {
    return;
  }
  field::Field* field = user.field();
  if (field == nullptr || !user.look().StampActiveEffectItemChange(now)) {
    return;
  }
  const bool ear = item_id == kBeastTamerTransparentEars;
  const std::string_view key =
      ear ? character::kBeastTamerEarKey : character::kBeastTamerTailKey;
  const bool visible = !IsEarTailQuestExSet(
      user.character_data().GetQuestEx(character::kBeastTamerLookQuestId, key));
  user.quests().SetQuestEx(character::kBeastTamerLookQuestId, key,
                           visible ? character::kBeastTamerPartShown
                                   : character::kBeastTamerPartHidden);
  field->user_pool().Broadcast(net::packets::user::BeastTamerEarTailVisible(
      user.character_id(),
      ear ? BeastTamerEarTailPart::kEar : BeastTamerEarTailPart::kTail,
      visible));
}

// 0x14B55D0 blinks the 59320 bulb when a step's coin count rises
LONEMS_JOB_EVENT(JobScope::Predicate(&IsGuardianBlessingsJob),
                 JobEvent::kLevelUp) {
  if (!IsLevelUpIncentiveJob(user.character_data().character_stat().job)) {
    return;
  }
  const wz::LevelUpIncentiveStep* step =
      wz::LevelUpIncentiveInfo::Get().GetStepOfLevel(event.level_up.new_level);
  if (step == nullptr) {
    return;
  }
  LevelUpPresentCoin& coin = UpsertPresentRecord(
      user.mutable_character_data().mutable_records().level_up_present_coins,
      static_cast<uint16_t>(step->step));
  if (coin.value == std::numeric_limits<uint16_t>::max()) {
    return;
  }
  ++coin.value;
  user.MarkDirty();
  user.socket().SendPacket(net::packets::user::LevelUpPresentCoinUpdate(coin));
}

// Runs after IncExp's level-ups, so a level-up opens QR 59343 here
LONEMS_JOB_EVENT(JobScope::Predicate(&IsGuardianBlessingsJob),
                 JobEvent::kExpGained) {
  GainGrowthSpurtExp(user, event.exp_gained);
}

// !level and older characters reach level 60 with no EXP gain
LONEMS_JOB_EVENT(job::JobScope::Predicate(&IsGuardianBlessingsJob),
                 job::JobEvent::kEnterField) {
  static_cast<void>(StartGrowthSpurt(user, GetGrowthSpurtInfo()));
}

LONEMS_JOB_EVENT(job::JobScope::Predicate(&IsGuardianBlessingsJob),
                 job::JobEvent::kAbilityUp) {
  const character::CharacterData& character = user.character_data();
  if (quest::GetQuestState(character, kBecomingHeroQuestId) !=
          quest::QuestState::kPerform ||
      character.GetQuestEx(kBecomingHeroQuestId, kBecomingHeroKey) ==
          kBecomingHeroDone) {
    return;
  }
  user.quests().SetQuestEx(kBecomingHeroQuestId, kBecomingHeroKey,
                           kBecomingHeroDone);
}

LONEMS_BEAST_MODE_CHANGED() {
  if (new_mode == BeastTamerMode::kNone) {
    return;
  }
  const size_t index = static_cast<size_t>(std::to_underlying(new_mode)) - 1;
  if (index >= kChannelingMedalKeys.size()) {
    return;
  }
  const std::string_view key = kChannelingMedalKeys[index];
  if (user.character_data().GetQuestEx(kChannelingMedalQuestId, key) ==
      kChannelingMedalEarned) {
    return;
  }
  user.quests().SetQuestEx(kChannelingMedalQuestId, key,
                           kChannelingMedalEarned);
}

}  // namespace lonems::game::skill
