#ifndef LONEMS_WZ_QUEST_INFO_H_
#define LONEMS_WZ_QUEST_INFO_H_

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "util/flat_int_index.h"
#include "wz/wz_package.h"

namespace lonems::wz {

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
#define LONEMS_QUEST_DECLARE_STRING(accessor, key) std::string_view accessor;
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

#undef LONEMS_QUEST_KEY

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

struct QuestIntField {
  uint8_t field = 0;
  int32_t value = 0;
};

struct QuestStringField {
  uint8_t field = 0;
  std::string_view value;
};

// Only the scalar fields an entry sets. Any other field reads as 0 or ""
struct QuestFields {
  std::span<const QuestIntField> ints;
  std::span<const QuestStringField> strings;

  [[nodiscard]] int32_t Int(uint8_t field) const {
    for (const QuestIntField& entry : ints) {
      if (entry.field == field) {
        return entry.value;
      }
    }
    return 0;
  }
  [[nodiscard]] std::string_view String(uint8_t field) const {
    for (const QuestStringField& entry : strings) {
      if (entry.field == field) {
        return entry.value;
      }
    }
    return {};
  }
};

#define LONEMS_QUEST_INT_GETTER(fields, keys, accessor, key) \
  [[nodiscard]] int32_t accessor() const {                   \
    return fields.Int(QuestFieldIndex(keys, key));           \
  }
#define LONEMS_QUEST_STRING_GETTER(fields, keys, accessor, key) \
  [[nodiscard]] std::string_view accessor() const {             \
    return fields.String(QuestFieldIndex(keys, key));           \
  }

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
  std::string_view potential_grade;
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
  std::string_view level_condition;
};

struct QuestInfoExDemand {
  std::string_view value;
  int32_t cond = 0;
  int32_t order = 0;
  std::string_view ex_variable;
  std::string_view condition_content;
};

// Check.img npcSpeech/<n>: a script entry has a script, a text entry speech
struct QuestNpcSpeech {
  int32_t npc = 0;
  int32_t order = 0;
  std::string_view script;
};

inline constexpr auto kQuestStartDemandSupportedKeys =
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
        "skill",         "buff",
        "exceptbuff",    "dressChanged",
        "charismaMin",   "insightMin",
        "willMin",       "craftMin",
        "senseMin",      "charmMin",
    });

inline constexpr auto kQuestCompleteDemandSupportedKeys =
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
        "ItemOrOption",  "buff",
        "exceptbuff",    "dressChanged",
        "npcSpeech",
    });

inline constexpr auto kQuestActSupportedKeys = std::to_array<std::string_view>({
    "exp",           "money",      "pop",         "item",
    "skill",         "sp",         "nextQuest",   "npc",
    "npcAct",        "order",      "quest",       "setEx",
    "info",          "infoNumber", "charismaEXP", "insightEXP",
    "willEXP",       "craftEXP",   "senseEXP",    "charmEXP",
    "transferField", "portalName", "buffItemID",
});

struct QuestDateBound {
  int64_t value = 0;
  bool present = false;
  bool valid = false;
};

// Check.img/<quest>/<0 start | 1 end>
struct QuestDemand {
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_INT_GETTER(fields, kQuestDemandIntKeys, accessor, key)
  LONEMS_QUEST_DEMAND_INTS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_STRING_GETTER(fields, kQuestDemandStringKeys, accessor, key)
  LONEMS_QUEST_DEMAND_STRINGS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER

  QuestFields fields;
  std::span<const int32_t> jobs;
  std::span<const int32_t> field_enter;
  std::span<const int32_t> equip_all_need;
  std::span<const int32_t> equip_select_need;
  std::span<const int32_t> pets;
  std::span<const QuestRecord> quests;
  std::span<const QuestItemDemand> items;
  std::span<const QuestMobDemand> mobs;
  std::span<const QuestSkillDemand> skills;
  std::span<const QuestInfoExDemand> info_ex;
  std::span<const QuestNpcSpeech> npc_speech;
  WzProperty property;
  QuestDateBound start_date;
  QuestDateBound end_date;
  bool supported = true;
  bool has_interval = false;
  bool has_gender = false;
  bool has_sub_job_flags = false;
};

struct QuestActItem {
  LONEMS_QUEST_ACT_ITEM_INTS(LONEMS_QUEST_DECLARE_INT)
  LONEMS_QUEST_ACT_ITEM_STRINGS(LONEMS_QUEST_DECLARE_STRING)
  // An absent gender means both, a present 0 means male
  bool has_gender = false;
};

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
  std::string_view key;
  std::string_view value;
};

struct QuestActSp {
  int32_t sp_value = 0;
  std::span<const int32_t> jobs;
};

// Act.img/<quest>/<0 start | 1 end>
struct QuestAct {
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_INT_GETTER(fields, kQuestActIntKeys, accessor, key)
  LONEMS_QUEST_ACT_INTS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_STRING_GETTER(fields, kQuestActStringKeys, accessor, key)
  LONEMS_QUEST_ACT_STRINGS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER

  QuestFields fields;
  std::span<const int32_t> jobs;
  std::span<const QuestActItem> items;
  std::span<const QuestActSkill> skills;
  std::span<const QuestRecord> quests;
  std::span<const QuestActSetEx> set_ex;
  std::span<const QuestActSp> sp;
  WzProperty property;
  bool supported = true;
  bool has_info = false;
};

#undef LONEMS_QUEST_DECLARE_INT
#undef LONEMS_QUEST_DECLARE_STRING

class QuestTemplate {
 public:
  [[nodiscard]] int32_t quest_id() const { return quest_id_; }

#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_INT_GETTER(fields_, kQuestInfoIntKeys, accessor, key)
  LONEMS_QUEST_INFO_INTS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER
#define LONEMS_QUEST_GETTER(accessor, key) \
  LONEMS_QUEST_STRING_GETTER(fields_, kQuestInfoStringKeys, accessor, key)
  LONEMS_QUEST_INFO_STRINGS(LONEMS_QUEST_GETTER)
#undef LONEMS_QUEST_GETTER

  [[nodiscard]] std::span<const int32_t> valid_fields() const {
    return valid_fields_;
  }
  [[nodiscard]] std::span<const int32_t> delete_items() const {
    return delete_items_;
  }
  [[nodiscard]] std::span<const int32_t> resigned_together_quests() const {
    return resigned_together_quests_;
  }

  [[nodiscard]] const QuestDemand& start_demand() const { return demand_[0]; }
  [[nodiscard]] const QuestDemand& complete_demand() const {
    return demand_[1];
  }
  [[nodiscard]] const QuestAct& start_act() const { return act_[0]; }
  [[nodiscard]] const QuestAct& complete_act() const { return act_[1]; }
  [[nodiscard]] WzProperty info() const { return info_; }

 private:
  friend class QuestInfo;

  int32_t quest_id_ = 0;
  QuestFields fields_;
  std::span<const int32_t> valid_fields_;
  std::span<const int32_t> delete_items_;
  std::span<const int32_t> resigned_together_quests_;
  WzProperty info_;
  std::array<QuestDemand, 2> demand_;
  std::array<QuestAct, 2> act_;
};

// Quest.wz QuestInfo.img, Check.img and Act.img joined by quest id. Strings
// view the package's mapped cache
// Character quest records key a quest by a u16 id
inline constexpr size_t kQuestIdCount = 65536;

class QuestInfo {
 public:
  [[nodiscard]] static QuestInfo Load(const WzPackage& quest_wz);
  [[nodiscard]] static const QuestInfo& Get();

  QuestInfo(const QuestInfo&) = delete;
  QuestInfo& operator=(const QuestInfo&) = delete;
  QuestInfo(QuestInfo&&) noexcept = default;
  QuestInfo& operator=(QuestInfo&&) noexcept = default;
  ~QuestInfo() = default;

  [[nodiscard]] const QuestTemplate* GetQuest(int32_t quest_id) const;
  [[nodiscard]] std::span<const QuestTemplate> quests() const {
    return quests_;
  }
  // True when the quest has a viewMedalItem (GetQuestDisplayMedal)
  [[nodiscard]] bool HasViewMedalItem(uint16_t quest_id) const {
    return view_medal_quests_.test(quest_id);
  }
  // True when some quest's Check.img end demand lists the item
  [[nodiscard]] bool IsCompleteDemandItem(int32_t item_id) const;

 private:
  QuestInfo() = default;

  class Builder;

  std::vector<QuestTemplate> quests_;
  util::FlatIntIndex quest_index_;
  std::vector<int32_t> ints_;
  std::vector<QuestIntField> int_fields_;
  std::vector<QuestStringField> string_fields_;
  std::vector<QuestRecord> records_;
  std::vector<QuestItemDemand> item_demands_;
  std::vector<QuestMobDemand> mob_demands_;
  std::vector<QuestSkillDemand> skill_demands_;
  std::vector<QuestInfoExDemand> info_ex_;
  std::vector<QuestNpcSpeech> npc_speech_;
  std::vector<QuestActItem> act_items_;
  std::vector<QuestActSkill> act_skills_;
  std::vector<QuestActSetEx> act_set_ex_;
  std::vector<QuestActSp> act_sp_;
  std::bitset<kQuestIdCount> view_medal_quests_;
  std::vector<int32_t> complete_demand_items_;
};

#undef LONEMS_QUEST_INT_GETTER
#undef LONEMS_QUEST_STRING_GETTER

}  // namespace lonems::wz

#endif  // LONEMS_WZ_QUEST_INFO_H_
