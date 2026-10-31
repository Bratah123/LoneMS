#ifndef LONEMS_WZ_QUEST_INFO_H_
#define LONEMS_WZ_QUEST_INFO_H_

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#ifndef LONEMS_WZ_INTERNED_STRING_DEFINED_
#define LONEMS_WZ_INTERNED_STRING_DEFINED_
// Compact 8-byte view over an interned WzPackage string pool entry (whose
// 4-byte little-endian byte length immediately precedes data_ in WzPackage).
class WzInternedString {
 public:
  constexpr WzInternedString() noexcept = default;

  [[nodiscard]] static constexpr WzInternedString FromPackageString(
      std::string_view s) noexcept {
    return WzInternedString(s.empty() ? nullptr : s.data());
  }

  [[nodiscard]] std::string_view view() const noexcept {
    if (data_ == nullptr) {
      return {};
    }
    uint32_t length = 0;
    std::memcpy(&length, data_ - sizeof(uint32_t), sizeof(length));
    return {data_, length};
  }

  // NOLINTNEXTLINE(google-explicit-constructor)
  [[nodiscard]] operator std::string_view() const noexcept { return view(); }

  [[nodiscard]] constexpr bool empty() const noexcept {
    return data_ == nullptr;
  }
  [[nodiscard]] size_t size() const noexcept { return view().size(); }
  [[nodiscard]] constexpr const char* data() const noexcept { return data_; }

  [[nodiscard]] friend bool operator==(WzInternedString lhs,
                                       WzInternedString rhs) noexcept {
    return lhs.data_ == rhs.data_ || lhs.view() == rhs.view();
  }
  [[nodiscard]] friend bool operator==(WzInternedString lhs,
                                       std::string_view rhs) noexcept {
    return lhs.view() == rhs;
  }

 private:
  constexpr explicit WzInternedString(const char* data) noexcept
      : data_(data) {}

  const char* data_ = nullptr;
};
static_assert(sizeof(WzInternedString) == sizeof(const char*));
#endif  // LONEMS_WZ_INTERNED_STRING_DEFINED_

#define LONEMS_QUEST_INFO_INTS(F)                            \
  F(area, "area")                                            \
  F(order, "order")                                          \
  F(auto_start, "autoStart")                                 \
  F(auto_pre_complete, "autoPreComplete")                    \
  F(auto_complete, "autoComplete")                           \
  F(auto_complete_action, "autoCompleteAction")              \
  F(auto_accept, "autoAccept")                               \
  F(auto_cancel, "autoCancel")                               \
  F(blocked, "blocked")                                      \
  F(resign_blocked, "resignBlocked")                         \
  F(self_start, "selfStart")                                 \
  F(self_complete, "selfComplete")                           \
  F(straight_start, "straightStart")                         \
  F(one_shot, "oneShot")                                     \
  F(is_time_event, "isTimeEvent")                            \
  F(daily_play_time, "dailyPlayTime")                        \
  F(time_limit, "timeLimit")                                 \
  F(time_limit2, "timeLimit2")                               \
  F(disable_at_start_tab, "disableAtStartTab")               \
  F(disable_at_perform_tab, "disableAtPerformTab")           \
  F(disable_at_complete_tab, "disableAtCompleteTab")         \
  F(disable_at_complete_balloon, "disableAtCompleteBalloon") \
  F(disable_at_npc, "disableAtNPC")                          \
  F(view_medal_item, "viewMedalItem")                        \
  F(medal_category, "medalCategory")                         \
  F(episode_category, "episodeCategory")                     \
  F(scenario_category, "scenarioCategory")                   \
  F(start_navi, "startNavi")                                 \
  F(target_map_id, "targetMapID")                            \
  F(return_map_id, "returnMapID")                            \
  F(selected_mob, "selectedMob")                             \
  F(selected_skill_id, "selectedSkillID")                    \
  F(auto_cancel_by_withdraw_duo, "autoCancelByWithdrawDuo")

#define LONEMS_QUEST_INFO_STRINGS(F) \
  F(name, "name")                    \
  F(parent, "parent")                \
  F(type, "type")                    \
  F(summary, "summary")              \
  F(demand_summary, "demandSummary") \
  F(reward_summary, "rewardSummary") \
  F(place_summary, "placeSummary")   \
  F(show_layer_tag, "showLayerTag")  \
  F(show_effect, "showEffect")       \
  F(target_pn, "targetPN")           \
  F(return_pn, "returnPN")           \
  F(sortkey, "sortkey")              \
  F(timer_ui, "timerUI")             \
  F(start_description, "0")          \
  F(progress_description, "1")       \
  F(complete_description, "2")

#define LONEMS_QUEST_DEMAND_INTS(F)                                      \
  F(npc, "npc")                                                          \
  F(lvmin, "lvmin")                                                      \
  F(lvmax, "lvmax")                                                      \
  F(level, "level")                                                      \
  F(order, "order")                                                      \
  F(interval, "interval")                                                \
  F(interval_t, "interval_t")                                            \
  F(day_by_day, "dayByDay")                                              \
  F(day_by_day_t, "dayByDay_t")                                          \
  F(day_n, "dayN")                                                       \
  F(day_n_t, "dayN_t")                                                   \
  F(weekly_repeat, "weeklyRepeat")                                       \
  F(info_number, "infoNumber")                                           \
  F(normal_auto_start, "normalAutoStart")                                \
  F(complete_npc_auto_guide, "completeNpcAutoGuide")                     \
  F(sub_job_flags, "subJobFlags")                                        \
  F(dress_changed, "dressChanged")                                       \
  F(not_in_teleport_item_limited_field, "notInTeleportItemLimitedField") \
  F(endmeso, "endmeso")                                                  \
  F(gender, "gender")                                                    \
  F(marriaged, "marriaged")                                              \
  F(pop, "pop")                                                          \
  F(fame_grade_req, "fameGradeReq")                                      \
  F(premium, "premium")                                                  \
  F(pettamenessmin, "pettamenessmin")                                    \
  F(charm_min, "charmMin")                                               \
  F(charisma_min, "charismaMin")                                         \
  F(insight_min, "insightMin")                                           \
  F(will_min, "willMin")                                                 \
  F(craft_min, "craftMin")                                               \
  F(sense_min, "senseMin")                                               \
  F(episode_quest, "episodeQuest")                                       \
  F(scenario_quest, "scenarioQuest")                                     \
  F(another_user_check_type, "anotherUserCheckType")                     \
  F(quest_or_option, "QuestOrOption")                                    \
  F(quest_record_and_option, "QuestRecordAndOption")                     \
  F(item_or_option, "ItemOrOption")                                      \
  F(vip_start_grade_min, "vipStartGradeMin")                             \
  F(vip_start_grade_max, "vipStartGradeMax")                             \
  F(vip_start_account, "vipStartAccount")                                \
  F(combo_kill, "comboKill")                                             \
  F(multi_kill, "multiKill")                                             \
  F(pvp_grade, "pvpGrade")                                               \
  F(morph, "morph")                                                      \
  F(random_group, "randomGroup")                                         \
  F(auto_start, "autoStart")                                             \
  F(another_user_or_check, "anotherUserORCheck")                         \
  F(charm, "charm")                                                      \
  F(damage_on_falling, "damageOnFalling")                                \
  F(death_count, "deathCount")                                           \
  F(duo, "duo")                                                          \
  F(duo_assist_point, "duoAssistPoint")                                  \
  F(fieldset_keep_time, "fieldsetkeeptime")                              \
  F(hp_r, "hpR")                                                         \
  F(mbmin, "mbmin")                                                      \
  F(pet_auto_speaking_limit, "petAutoSpeakingLimit")                     \
  F(pet_recall_limit, "petRecallLimit")                                  \
  F(purchase_period_above, "purchasePeriodAbove")                        \
  F(user_interact, "userInteract")

#define LONEMS_QUEST_DEMAND_STRINGS(F) \
  F(start_script, "startscript")       \
  F(end_script, "endscript")           \
  F(start, "start")                    \
  F(end, "end")                        \
  F(start_t, "start_t")                \
  F(end_t, "end_t")                    \
  F(worldmin, "worldmin")              \
  F(worldmax, "worldmax")              \
  F(buff, "buff")                      \
  F(exceptbuff, "exceptbuff")          \
  F(fieldset, "fieldset")              \
  F(info_account, "infoAccount")

#define LONEMS_QUEST_ACT_INTS(F)          \
  F(exp, "exp")                           \
  F(money, "money")                       \
  F(pop, "pop")                           \
  F(npc, "npc")                           \
  F(next_quest, "nextQuest")              \
  F(transfer_field, "transferField")      \
  F(buff_item_id, "buffItemID")           \
  F(ask, "ask")                           \
  F(lvmin, "lvmin")                       \
  F(lvmax, "lvmax")                       \
  F(interval, "interval")                 \
  F(charisma_exp, "charismaEXP")          \
  F(insight_exp, "insightEXP")            \
  F(will_exp, "willEXP")                  \
  F(craft_exp, "craftEXP")                \
  F(sense_exp, "senseEXP")                \
  F(charm_exp, "charmEXP")                \
  F(pettameness, "pettameness")           \
  F(petspeed, "petspeed")                 \
  F(petskill, "petskill")                 \
  F(info_number, "infoNumber")            \
  F(normal_auto_start, "normalAutoStart") \
  F(order, "order")

#define LONEMS_QUEST_ACT_STRINGS(F) \
  F(info, "info")                   \
  F(npc_act, "npcAct")              \
  F(portal_name, "portalName")      \
  F(message, "message")             \
  F(start, "start")                 \
  F(end, "end")                     \
  F(start_script, "startscript")    \
  F(end_script, "endscript")

#define LONEMS_QUEST_ACT_ITEM_INTS(F)  \
  F(id, "id")                          \
  F(count, "count")                    \
  F(prop, "prop")                      \
  F(job, "job")                        \
  F(job_ex, "jobEx")                   \
  F(gender, "gender")                  \
  F(period, "period")                  \
  F(var, "var")                        \
  F(resign_remove, "resignRemove")     \
  F(potential_count, "potentialCount") \
  F(until_mid_night, "untilMidNight")  \
  F(name, "name")                      \
  F(order, "order")

#define LONEMS_QUEST_ACT_ITEM_STRINGS(F) \
  F(potential_grade, "potentialGrade")   \
  F(date_expire, "dateExpire")

#define LONEMS_QUEST_DECLARE_INT(accessor, key) int32_t accessor = 0;
#define LONEMS_QUEST_DECLARE_STRING(accessor, key) WzInternedString accessor;
#define LONEMS_QUEST_KEY(accessor, key) key,

inline constexpr auto kQuestInfoIntKeys =
    std::to_array<std::string_view>({LONEMS_QUEST_INFO_INTS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestInfoStringKeys = std::to_array<std::string_view>(
    {LONEMS_QUEST_INFO_STRINGS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestDemandIntKeys = std::to_array<std::string_view>(
    {LONEMS_QUEST_DEMAND_INTS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestDemandStringKeys = std::to_array<std::string_view>(
    {LONEMS_QUEST_DEMAND_STRINGS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestActIntKeys =
    std::to_array<std::string_view>({LONEMS_QUEST_ACT_INTS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestActStringKeys = std::to_array<std::string_view>(
    {LONEMS_QUEST_ACT_STRINGS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestActItemIntKeys = std::to_array<std::string_view>(
    {LONEMS_QUEST_ACT_ITEM_INTS(LONEMS_QUEST_KEY)});
inline constexpr auto kQuestActItemStringKeys = std::to_array<std::string_view>(
    {LONEMS_QUEST_ACT_ITEM_STRINGS(LONEMS_QUEST_KEY)});

#undef LONEMS_QUEST_KEY

inline constexpr auto kSupportedStartDemandKeys =
    std::to_array<std::string_view>({
        "npc",           "lvmin",
        "lvmax",         "interval",
        "dayByDay",      "weeklyRepeat",
        "pop",           "gender",
        "start",         "end",
        "job",           "fieldEnter",
        "quest",         "item",
        "order",         "normalAutoStart",
        "infoNumber",    "completeNpcAutoGuide",
        "interval_t",    "dayByDay_t",
        "dayN_t",        "start_t",
        "end_t",         "startscript",
        "subJobFlags",   "infoex",
        "QuestOrOption", "QuestRecordAndOption",
        "ItemOrOption",  "notInTeleportItemLimitedField",
    });

inline constexpr auto kSupportedCompleteDemandKeys =
    std::to_array<std::string_view>({
        "npc",           "lvmin",
        "lvmax",         "interval",
        "dayByDay",      "weeklyRepeat",
        "pop",           "gender",
        "start",         "end",
        "job",           "fieldEnter",
        "quest",         "item",
        "order",         "normalAutoStart",
        "infoNumber",    "completeNpcAutoGuide",
        "interval_t",    "dayByDay_t",
        "dayN_t",        "start_t",
        "end_t",         "mob",
        "endmeso",       "endscript",
        "subJobFlags",   "infoex",
        "QuestOrOption", "QuestRecordAndOption",
        "ItemOrOption",
    });

inline constexpr auto kSupportedActKeys = std::to_array<std::string_view>({
    "exp",           "money",      "pop",         "item",
    "skill",         "sp",         "nextQuest",   "npc",
    "npcAct",        "order",      "quest",       "setEx",
    "info",          "infoNumber", "charismaEXP", "insightEXP",
    "willEXP",       "craftEXP",   "senseEXP",    "charmEXP",
    "transferField", "portalName",
});

// Act.img item keys PlanAct reads, the rest are reported
inline constexpr auto kSupportedActItemKeys = std::to_array<std::string_view>(
    {"id", "count", "prop", "job", "jobEx", "gender", "period", "dateExpire",
     "order", "potentialGrade"});

template <size_t N>
consteval uint8_t QuestFieldIndex(const std::array<std::string_view, N>& keys,
                                  std::string_view key) {
  static_assert(N < 256);
  for (size_t i = 0; i < N; ++i) {
    if (keys[i] == key) {
      return static_cast<uint8_t>(i);
    }
  }
  return static_cast<uint8_t>(N);
}

// Character quest records key a quest by a u16 id
inline constexpr size_t kQuestIdCount = 65536;

// A quest/<n> entry of Check.img or Act.img: another quest and its state
struct QuestRecord {
  int32_t id = 0;
  int32_t state = 0;
  int32_t order = 0;
};

struct QuestItemDemand {
  int32_t id = 0;
  int32_t count = 0;
  int32_t order = 0;
  int32_t secret = 0;
  WzInternedString potential_grade;
};

// `order` is the mob's slot in the quest record's kill-count string
struct QuestMobDemand {
  int32_t id = 0;
  int32_t count = 0;
  int32_t order = 0;
};

struct QuestSkillDemand {
  int32_t id = 0;
  int32_t acquire = 0;
  int32_t level = 0;
  WzInternedString level_condition;
};

struct QuestInfoExDemand {
  WzInternedString value;
  int32_t cond = 0;
  int32_t order = 0;
  WzInternedString ex_variable;
  WzInternedString condition_content;
};

struct QuestActItem {
  LONEMS_QUEST_ACT_ITEM_INTS(LONEMS_QUEST_DECLARE_INT)
  // An absent gender means both, a present 0 means male
  bool has_gender = false;
  LONEMS_QUEST_ACT_ITEM_STRINGS(LONEMS_QUEST_DECLARE_STRING)
};
static_assert(sizeof(QuestActItem) == 72);

struct QuestActSkill {
  int32_t id = 0;
  int32_t skill_level = 0;
  int32_t master_level = 0;
  int32_t only_master_level = 0;
  int32_t acquire = 0;
  std::span<const int32_t> jobs;
};

struct QuestActSetEx {
  int32_t qr_id = 0;
  WzInternedString key;
  WzInternedString value;
};

struct QuestActSp {
  int32_t sp_value = 0;
  std::span<const int32_t> jobs;
};

#undef LONEMS_QUEST_DECLARE_INT
#undef LONEMS_QUEST_DECLARE_STRING

struct QuestKeyCount {
  std::string_view key;
  int32_t count = 0;
};

struct QuestCoverageStats {
  std::vector<QuestKeyCount> unsupported_start_demand;
  std::vector<QuestKeyCount> unsupported_complete_demand;
  std::vector<QuestKeyCount> unsupported_act;
  std::vector<QuestKeyCount> unsupported_act_item;
};

class QuestTemplate;
struct QuestDemand;
struct QuestAct;

namespace detail {

inline constexpr uint16_t kNoQuestIndex = 0xFFFF;

struct QuestStorage {
  std::vector<int32_t> quest_ids;
  std::vector<QuestTemplate> quests;
  std::vector<QuestDemand> demands;
  std::vector<QuestAct> acts;
  std::vector<int32_t> ints;
  std::vector<uint8_t> int_field_keys;
  std::vector<int32_t> int_field_values;
  std::vector<uint8_t> string_field_keys;
  std::vector<uint32_t> string_field_offsets;
  const char* string_base = nullptr;
  std::vector<QuestRecord> records;
  std::vector<QuestItemDemand> item_demands;
  std::vector<QuestMobDemand> mob_demands;
  std::vector<QuestSkillDemand> skill_demands;
  std::vector<QuestInfoExDemand> info_ex;
  std::vector<QuestActItem> act_items;
  std::vector<QuestActSkill> act_skills;
  std::vector<QuestActSetEx> act_set_ex;
  std::vector<QuestActSp> act_sp;
  std::array<uint16_t, kQuestIdCount> index_by_u16{};
  std::bitset<kQuestIdCount> view_medal_quests;
  QuestCoverageStats coverage;
  bool use_u16_lut = false;

  [[nodiscard]] constexpr int32_t Int(uint32_t offset, uint8_t count,
                                      uint8_t field) const noexcept {
    const uint8_t* keys = int_field_keys.data() + offset;
    for (uint8_t i = 0; i < count; ++i) {
      if (keys[i] == field) {
        return int_field_values[offset + i];
      }
    }
    return 0;
  }

  [[nodiscard]] std::string_view String(
      uint32_t offset, uint8_t count, uint8_t field) const noexcept {
    if (string_base == nullptr) [[unlikely]] {
      return {};
    }
    const uint8_t* keys = string_field_keys.data() + offset;
    for (uint8_t i = 0; i < count; ++i) {
      if (keys[i] == field) {
        const char* ptr = string_base + string_field_offsets[offset + i];
        uint32_t length = 0;
        std::memcpy(&length, ptr - sizeof(uint32_t), sizeof(length));
        return {ptr, length};
      }
    }
    return {};
  }
};

}  // namespace detail

#define LONEMS_QUEST_INT_GETTER(keys, accessor, key)                     \
  [[nodiscard]] int32_t accessor() const noexcept {                      \
    return storage_ != nullptr                                           \
               ? storage_->Int(int_offset_, int_count_,                  \
                               QuestFieldIndex(keys, key))               \
               : 0;                                                      \
  }
#define LONEMS_QUEST_STRING_GETTER(keys, accessor, key)                  \
  [[nodiscard]] std::string_view accessor() const noexcept {             \
    return storage_ != nullptr                                           \
               ? storage_->String(string_offset_, string_count_,         \
                                  QuestFieldIndex(keys, key))            \
               : std::string_view{};                                     \
  }

// Check.img/<quest>/<0 start | 1 end>
struct QuestDemand {
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_INT_GETTER(kQuestDemandIntKeys, accessor, key)
  LONEMS_QUEST_DEMAND_INTS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_STRING_GETTER(kQuestDemandStringKeys, accessor, key)
  LONEMS_QUEST_DEMAND_STRINGS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER

  [[nodiscard]] std::span<const int32_t> jobs() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints).subspan(int_list_offset_, jobs_count_);
  }
  [[nodiscard]] std::span<const int32_t> field_enter() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints)
        .subspan(int_list_offset_ + jobs_count_, field_enter_count_);
  }
  [[nodiscard]] std::span<const int32_t> equip_all_need() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints)
        .subspan(int_list_offset_ + jobs_count_ + field_enter_count_,
                 equip_all_count_);
  }
  [[nodiscard]] std::span<const int32_t> equip_select_need() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints)
        .subspan(int_list_offset_ + jobs_count_ + field_enter_count_ +
                     equip_all_count_,
                 equip_select_count_);
  }
  [[nodiscard]] std::span<const int32_t> pets() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints)
        .subspan(int_list_offset_ + jobs_count_ + field_enter_count_ +
                     equip_all_count_ + equip_select_count_,
                 pets_count_);
  }
  [[nodiscard]] std::span<const QuestRecord> quests() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->records).subspan(quests_offset_, quests_count_);
  }
  [[nodiscard]] std::span<const QuestItemDemand> items() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->item_demands)
        .subspan(items_offset_, items_count_);
  }
  [[nodiscard]] std::span<const QuestMobDemand> mobs() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->mob_demands).subspan(mobs_offset_, mobs_count_);
  }
  [[nodiscard]] std::span<const QuestSkillDemand> skills() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->skill_demands)
        .subspan(skills_offset_, skills_count_);
  }
  [[nodiscard]] std::span<const QuestInfoExDemand> info_ex() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->info_ex).subspan(info_ex_offset_, info_ex_count_);
  }

  const detail::QuestStorage* storage_ = nullptr;
  uint32_t int_offset_ = 0;
  uint32_t string_offset_ = 0;
  uint32_t int_list_offset_ = 0;
  uint16_t quests_offset_ = 0;
  uint16_t items_offset_ = 0;
  uint16_t mobs_offset_ = 0;
  uint16_t skills_offset_ = 0;
  uint16_t info_ex_offset_ = 0;
  uint8_t int_count_ = 0;
  uint8_t string_count_ = 0;
  uint8_t jobs_count_ = 0;
  uint8_t field_enter_count_ = 0;
  uint8_t equip_all_count_ = 0;
  uint8_t equip_select_count_ = 0;
  uint8_t pets_count_ = 0;
  uint8_t quests_count_ = 0;
  uint8_t items_count_ = 0;
  uint8_t mobs_count_ = 0;
  uint8_t skills_count_ = 0;
  uint8_t info_ex_count_ = 0;
  bool supported = true;
  bool has_interval = false;
  bool has_gender = false;
  bool has_sub_job_flags = false;
};
static_assert(sizeof(QuestDemand) == 48);

// Act.img/<quest>/<0 start | 1 end>
struct QuestAct {
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_INT_GETTER(kQuestActIntKeys, accessor, key)
  LONEMS_QUEST_ACT_INTS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_STRING_GETTER(kQuestActStringKeys, accessor, key)
  LONEMS_QUEST_ACT_STRINGS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER

  [[nodiscard]] std::span<const int32_t> jobs() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints).subspan(jobs_offset_, jobs_count_);
  }
  [[nodiscard]] std::span<const QuestActItem> items() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->act_items).subspan(items_offset_, items_count_);
  }
  [[nodiscard]] std::span<const QuestActSkill> skills() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->act_skills)
        .subspan(skills_offset_, skills_count_);
  }
  [[nodiscard]] std::span<const QuestRecord> quests() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->records).subspan(quests_offset_, quests_count_);
  }
  [[nodiscard]] std::span<const QuestActSetEx> set_ex() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->act_set_ex)
        .subspan(set_ex_offset_, set_ex_count_);
  }
  [[nodiscard]] std::span<const QuestActSp> sp() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->act_sp).subspan(sp_offset_, sp_count_);
  }

  const detail::QuestStorage* storage_ = nullptr;
  uint32_t int_offset_ = 0;
  uint32_t string_offset_ = 0;
  uint32_t jobs_offset_ = 0;
  uint16_t items_offset_ = 0;
  uint16_t skills_offset_ = 0;
  uint16_t quests_offset_ = 0;
  uint16_t set_ex_offset_ = 0;
  uint16_t sp_offset_ = 0;
  uint8_t int_count_ = 0;
  uint8_t string_count_ = 0;
  uint8_t jobs_count_ = 0;
  uint8_t items_count_ = 0;
  uint8_t skills_count_ = 0;
  uint8_t quests_count_ = 0;
  uint8_t set_ex_count_ = 0;
  uint8_t sp_count_ = 0;
  bool supported = true;
  bool has_info = false;
};
static_assert(sizeof(QuestAct) == 40);

class QuestTemplate {
 public:
  [[nodiscard]] int32_t quest_id() const noexcept { return quest_id_; }

#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_INT_GETTER(kQuestInfoIntKeys, accessor, key)
  LONEMS_QUEST_INFO_INTS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_STRING_GETTER(kQuestInfoStringKeys, accessor, key)
  LONEMS_QUEST_INFO_STRINGS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER

  [[nodiscard]] std::span<const int32_t> valid_fields() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints).subspan(list_offset_, valid_field_count_);
  }
  [[nodiscard]] std::span<const int32_t> delete_items() const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints)
        .subspan(list_offset_ + valid_field_count_, delete_item_count_);
  }
  [[nodiscard]] std::span<const int32_t> resigned_together_quests()
      const noexcept {
    if (storage_ == nullptr) [[unlikely]] {
      return {};
    }
    return std::span(storage_->ints)
        .subspan(list_offset_ + valid_field_count_ + delete_item_count_,
                 resigned_quest_count_);
  }

  [[nodiscard]] const QuestDemand& start_demand() const noexcept {
    static constexpr QuestDemand kEmpty{};
    return storage_ != nullptr ? storage_->demands[demand_index_[0]] : kEmpty;
  }
  [[nodiscard]] const QuestDemand& complete_demand() const noexcept {
    static constexpr QuestDemand kEmpty{};
    return storage_ != nullptr ? storage_->demands[demand_index_[1]] : kEmpty;
  }
  [[nodiscard]] const QuestAct& start_act() const noexcept {
    static constexpr QuestAct kEmpty{};
    return storage_ != nullptr ? storage_->acts[act_index_[0]] : kEmpty;
  }
  [[nodiscard]] const QuestAct& complete_act() const noexcept {
    static constexpr QuestAct kEmpty{};
    return storage_ != nullptr ? storage_->acts[act_index_[1]] : kEmpty;
  }

 private:
  friend class QuestInfo;

  const detail::QuestStorage* storage_ = nullptr;
  int32_t quest_id_ = 0;
  std::array<uint16_t, 2> demand_index_{};
  std::array<uint16_t, 2> act_index_{};
  uint32_t int_offset_ = 0;
  uint32_t string_offset_ = 0;
  uint32_t list_offset_ = 0;
  uint16_t valid_field_count_ = 0;
  uint16_t delete_item_count_ = 0;
  uint16_t resigned_quest_count_ = 0;
  uint8_t int_count_ = 0;
  uint8_t string_count_ = 0;
};

static_assert(sizeof(QuestTemplate) == 40);

// Quest.wz QuestInfo.img, Check.img and Act.img joined by quest id. Strings
// view the package's mapped cache
class QuestInfo {
 public:
  [[nodiscard]] static QuestInfo Load(const WzPackage& quest_wz);
  [[nodiscard]] static const QuestInfo& Get();

  QuestInfo(const QuestInfo&) = delete;
  QuestInfo& operator=(const QuestInfo&) = delete;
  QuestInfo(QuestInfo&&) noexcept = default;
  QuestInfo& operator=(QuestInfo&&) noexcept = default;
  ~QuestInfo() = default;

  [[nodiscard]] const QuestTemplate* GetQuest(int32_t quest_id) const noexcept {
    if (quest_id < 0 || !storage_) [[unlikely]] {
      return nullptr;
    }
    const detail::QuestStorage& s = *storage_;
    if (s.use_u16_lut &&
        static_cast<uint32_t>(quest_id) < kQuestIdCount) [[likely]] {
      const uint16_t idx = s.index_by_u16[static_cast<size_t>(quest_id)];
      return idx != detail::kNoQuestIndex ? &s.quests[idx] : nullptr;
    }
    return GetQuestFallback(quest_id);
  }
  [[nodiscard]] std::span<const QuestTemplate> quests() const noexcept {
    return storage_ ? std::span<const QuestTemplate>(storage_->quests)
                    : std::span<const QuestTemplate>{};
  }
  // True when the quest has a viewMedalItem (GetQuestDisplayMedal)
  [[nodiscard]] bool HasViewMedalItem(uint16_t quest_id) const noexcept {
    return storage_ && storage_->view_medal_quests.test(quest_id);
  }
  [[nodiscard]] const QuestCoverageStats& coverage() const noexcept {
    static const QuestCoverageStats kEmpty{};
    return storage_ ? storage_->coverage : kEmpty;
  }

 private:
  QuestInfo() = default;

  [[nodiscard]] const QuestTemplate* GetQuestFallback(
      int32_t quest_id) const noexcept;

  class Builder;

  std::unique_ptr<detail::QuestStorage> storage_;
};

#undef LONEMS_QUEST_INT_GETTER
#undef LONEMS_QUEST_STRING_GETTER

}  // namespace lonems::wz

#endif  // LONEMS_WZ_QUEST_INFO_H_
