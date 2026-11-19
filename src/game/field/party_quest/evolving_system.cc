
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/evolving_constants.h"
#include "game/constants/reward_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/changeable_mob.h"
#include "game/mob/mob.h"
#include "game/reward/reward.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/core_info.h"
#include "wz/quest_info.h"

namespace lonems::game::field {
namespace {

constexpr int32_t kFirstEvolvingLink = 957010000;
constexpr int32_t kControlField = 957019000;
constexpr int32_t kLinkStride = 1000;
constexpr int32_t kLinkFive = 957014000;
constexpr int32_t kFirstBackgroundField = 957030000;
constexpr int32_t kLastBackgroundField = 957030007;
constexpr int32_t kLinkCount = 9;
constexpr uint16_t kMedalRecord = 1842;
constexpr int32_t kMedalCoreUses = 500;
constexpr int32_t kMedalPartyRuns = 35;
constexpr int32_t kExtraRewardChance = constants::kRewardProbMax / 10;
constexpr std::array<uint16_t, 16> kRunMissions = {
    1820, 1821, 1822, 1823, 1824, 1825, 1826, 1827,
    1828, 1829, 1832, 1833, 1834, 1836, 1837, 1838};

struct EvolvingMobSkin {
  std::string_view name;
  std::array<MobImageOverride, 11> images;
};

constexpr EvolvingMobSkin MakeSkin(const std::string_view name,
                                   const std::array<int32_t, 7>& images,
                                   const int32_t f1 = 0) {
  return {.name = name,
          .images = {
              {{.template_id = 9306000, .image_id = images[0]},
               {.template_id = 9306001, .image_id = images[1]},
               {.template_id = 9306002, .image_id = images[2]},
               {.template_id = 9306003, .image_id = images[3]},
               {.template_id = 9306004, .image_id = images[5]},
               {.template_id = 9306005, .image_id = 9306004},
               {.template_id = 9306006, .image_id = images[4]},
               {.template_id = 9306007, .image_id = f1 == 0 ? images[1] : f1},
               {.template_id = 9306008, .image_id = images[3]},
               {.template_id = 9306101, .image_id = images[6]},
               {.template_id = 9306200, .image_id = images[4]}}}};
}

constexpr std::array kEvolvingSkins{
    MakeSkin("classic",
             {1210101, 1130100, 9306300, 1210102, 2230101, 3210100, 9306306},
             9306307),
    MakeSkin("sprite",
             {3000007, 6230300, 9306301, 5250006, 5250005, 3230200, 5250007}),
    MakeSkin("ghost",
             {4230102, 9420511, 5300100, 8142000, 8143000, 5130107, 5220002}),
    MakeSkin("animal",
             {6130207, 2100108, 9306302, 5120500, 6130203, 5100003, 5100005},
             9306308),
    MakeSkin("plant",
             {150001, 5120501, 9306303, 2100103, 2100104, 3110303, 3220000},
             9306309),
    MakeSkin("thief",
             {2150000, 6500000, 9306304, 6130204, 6220000, 9300414, 8150201}),
    MakeSkin("bigSize",
             {4230600, 7130100, 9306305, 6300000, 6400000, 6400100, 8140701})};

struct EvolvingSpawn {
  int32_t mob_id;
  int32_t x;
  int32_t y;
};

struct LinkEffects {
  int32_t level_bonus = 0;
  int32_t population = 0;
  mob::ChangeableMobModifiers stats{.use_boss_flag = true};
  mob::ChangeableMobScaler scaler{1};
  reward::FieldRewardModifiers rewards;
  std::vector<EvolvingSpawn> spawns;
};

void AddLinkCore(LinkEffects& link, const wz::CoreSpec& core,
                 const int32_t index) {
  link.level_bonus += core.mob_lv;
  link.stats.hp_rate += core.mob_hp_rate;
  link.stats.attack_rate += core.mob_attack_rate;
  link.stats.defense_rate += core.mob_defense_rate;
  link.population += core.mob_rate + core.mob_rate_special;
  link.rewards.party_exp_rate += core.party_exp + core.party_exp_special;
  link.rewards.drop_rate += core.drop_rate + core.drop_rate_special;
  if (core.drop_rate_herb != 0) {
    link.rewards.item_rates.push_back(
        {.first = 4022000, .last = 4022999, .rate = core.drop_rate_herb});
  }
  if (core.drop_rate_mineral != 0) {
    link.rewards.item_rates.push_back(
        {.first = 4010000, .last = 4010999, .rate = core.drop_rate_mineral});
    link.rewards.item_rates.push_back(
        {.first = 4020000, .last = 4020999, .rate = core.drop_rate_mineral});
  }
  if (core.drop_rare_equip != 0) {
    link.rewards.guaranteed_potential = true;
  }
  if (!core.rewards.empty()) {
    link.rewards.random_items.push_back(
        {.items = core.rewards, .prob = kExtraRewardChance, .boss_only = true});
  }
  for (const wz::CoreRegenPoint& point : core.regen_points) {
    if (point.link == index) {
      link.spawns.push_back(
          {.mob_id = core.mob_id, .x = point.x, .y = point.y});
    }
  }
}

int32_t AddMedalProgress(user::User& user, const std::string_view key,
                         const int32_t amount, const int32_t goal) {
  const int32_t old = std::clamp(
      util::ParseInt32(user.character_data().GetQuestEx(kMedalRecord, key))
          .value_or(0),
      0, goal);
  const int32_t next = std::min(old + amount, goal);
  if (next != old) {
    user.SetQuestEx(kMedalRecord, key, std::to_string(next));
  }
  return next;
}

class EvolvingSystemRules final : public PartyQuestRules {
 public:
  void Configure(const PartyQuestStart& start) override {
    leader_id_ = start.leader_id;
    for (const int32_t id : start.options) {
      const wz::CoreSpec* core = wz::CoreInfo::Get().Find(id);
      if (core == nullptr) {
        continue;
      }
      ++cores_used_;
      if (core->background != 0) {
        background_ = core->background;
      }
      if (!core->bgm.empty()) {
        bgm_ = core->bgm;
      }
      if (!core->mob_skin.empty()) {
        const auto* const skin = std::ranges::find(
            kEvolvingSkins, core->mob_skin, &EvolvingMobSkin::name);
        if (skin != kEvolvingSkins.end()) {
          images_ = skin->images;
        }
      }
      if (core->quest_id != 0) {
        if (const wz::QuestTemplate* quest =
                wz::QuestInfo::Get().GetQuest(core->quest_id)) {
          missions_.push_back(&quest->start_demand());
        }
      }
      for (int32_t link = 1; link <= kLinkCount; ++link) {
        if (core->AppliesToLink(link)) {
          AddLinkCore(links_[static_cast<size_t>(link - 1)], *core, link);
        }
      }
    }
    for (LinkEffects& link : links_) {
      link.scaler = mob::ChangeableMobScaler(
          std::clamp(start.mob_level + link.level_bonus, 1,
                     constants::kMaxEvolvingMobLevel),
          link.stats);
    }
  }

  [[nodiscard]] int32_t ResolveField(const int32_t field_id) const override {
    if (field_id == kLinkFive || (field_id >= kFirstBackgroundField &&
                                  field_id <= kLastBackgroundField)) {
      return background_ == 0 ? kLinkFive : background_;
    }
    return field_id;
  }

  void PrepareField(Field& field) override {
    const int32_t id =
        field.field_id() == background_ ? kLinkFive : field.field_id();
    if (id < kFirstEvolvingLink || id >= kControlField) {
      return;
    }
    LinkEffects& link =
        links_[static_cast<size_t>((id - kFirstEvolvingLink) / kLinkStride)];
    field.mob_pool().set_mob_scaler(&link.scaler);
    field.mob_pool().IncreasePopulation(link.population);
    field.mob_pool().set_ref_image_mobs(images_);
    field.set_reward_modifiers(link.rewards);
    for (const EvolvingSpawn& spawn : link.spawns) {
      static_cast<void>(field.SpawnMob(spawn.mob_id, spawn.x, spawn.y,
                                       mob::MobAppearType::kRegen));
    }
  }

  void OnAdmitted(const FieldInstance& instance, user::User& user) override {
    for (const uint16_t quest_id : kRunMissions) {
      user.ResetQuestWithoutAct(quest_id);
    }
    SetMissions(user, true);
    const bool leader = user.character_id() == leader_id_;
    const bool party = instance.members().size() > 1;
    const int32_t used =
        AddMedalProgress(user, "use", leader ? cores_used_ : 0, kMedalCoreUses);
    const int32_t invited = AddMedalProgress(
        user, "invite", leader && party ? 1 : 0, kMedalPartyRuns);
    const int32_t visited = AddMedalProgress(
        user, "visit", !leader && party ? 1 : 0, kMedalPartyRuns);
    if (used == kMedalCoreUses && invited == kMedalPartyRuns &&
        visited == kMedalPartyRuns &&
        user.character_data().GetQuestEx(kMedalRecord, "clear") != "1") {
      user.SetQuestEx(kMedalRecord, "clear", "1");
    }
  }

  void OnUserEntered(const FieldInstance&, user::User& user,
                     const int32_t field_id) override {
    if (!bgm_.empty() && field_id != kControlField) {
      user.socket().SendPacket(
          net::packets::field::FieldEffectChangeBgm(bgm_, 0));
    }
  }

  void OnMemberLeaving(user::User& user) override { SetMissions(user, false); }

 private:
  void SetMissions(user::User& user, const bool active) const {
    for (const wz::QuestDemand* mission : missions_) {
      for (const wz::QuestInfoExDemand& entry : mission->info_ex) {
        const auto record = static_cast<uint16_t>(mission->info_number());
        user.SetQuestEx(record, entry.ex_variable, active ? entry.value : "0");
      }
    }
  }

  uint32_t leader_id_ = 0;
  int32_t cores_used_ = 0;
  int32_t background_ = 0;
  std::string_view bgm_;
  std::span<const MobImageOverride> images_;
  std::array<LinkEffects, kLinkCount> links_;
  std::vector<const wz::QuestDemand*> missions_;
};

LONEMS_PARTY_QUEST_RULES(EvolvingSystemRules, "evolving_system");

}  // namespace
}  // namespace lonems::game::field
