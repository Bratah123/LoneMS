#ifndef LONEMS_GAME_REWARD_REWARD_H_
#define LONEMS_GAME_REWARD_REWARD_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/constants/item/reward_constants.h"
#include "util/rng.h"
#include "wz/mob_info.h"

namespace lonems::game::stat {
class TemporaryStats;
struct PassiveSkillData;
class SecondaryStat;
}  // namespace lonems::game::stat

namespace lonems::game::reward {

struct RewardEntry {
  int32_t item_id = 0;
  int32_t min = 1;
  int32_t max = 1;
  int32_t prob = 0;
  uint16_t quest_id = 0;
  int32_t period_minutes = 0;
  uint8_t group_size = 1;
};

struct MesoReward {
  int32_t min = 0;
  int32_t max = 0;
  int32_t prob = 0;
  int32_t piles = 1;
};

struct MobReward {
  int32_t mob_id = 0;
  // Overrides the meso rule when set
  std::optional<MesoReward> meso;
  uint32_t first_entry = 0;
  uint32_t entry_count = 0;
  // global = false: the [[global]] drops skip this mob
  bool global = true;
};

// The drops of a gather reactor, data/reward/reactor
struct ReactorReward {
  int32_t reactor_id = 0;
  uint32_t first_entry = 0;
  uint32_t entry_count = 0;
};

struct BoxRewardEntry {
  int32_t item_id = 0;
  int32_t min = 1;
  int32_t max = 1;
  int32_t weight = 0;
  int32_t period_minutes = 0;
  std::vector<int32_t> jobs;
  uint16_t job_category_bits = 0;

  [[nodiscard]] bool job_filtered() const {
    return !jobs.empty() || job_category_bits != 0;
  }
};

struct BoxReward {
  int32_t box_item_id = 0;
  std::vector<BoxRewardEntry> entries;
};

[[nodiscard]] bool BoxEntryAllowsJob(const BoxRewardEntry& entry, int32_t job);

[[nodiscard]] const BoxRewardEntry* RollBoxEntry(
    std::span<const BoxRewardEntry* const> candidates, util::Rng& rng);

// A drop from every mob whose level is in [min_level, max_level]
struct GlobalReward {
  RewardEntry entry;
  int32_t min_level = 0;
  int32_t max_level = 0;
};

// A mob table entry for an item, the world map's quest item search
struct ItemDropper {
  int32_t item_id = 0;
  int32_t mob_id = 0;
  uint16_t quest_id = 0;
};

// Every reward table, sorted by mob id. Immutable once built
class RewardInfo {
 public:
  RewardInfo() = default;
  RewardInfo(std::vector<MobReward> mobs, std::vector<RewardEntry> entries,
             std::vector<GlobalReward> globals,
             std::vector<ReactorReward> reactors = {},
             std::vector<BoxReward> boxes = {});

  [[nodiscard]] const MobReward* GetMob(int32_t mob_id) const;
  [[nodiscard]] std::span<const RewardEntry> entries(
      const MobReward& mob) const {
    return std::span(entries_).subspan(mob.first_entry, mob.entry_count);
  }
  [[nodiscard]] std::span<const MobReward> mobs() const { return mobs_; }
  [[nodiscard]] std::span<const ReactorReward> reactors() const {
    return reactors_;
  }
  [[nodiscard]] const ReactorReward* GetReactor(int32_t reactor_id) const;
  [[nodiscard]] const BoxReward* GetBox(int32_t box_item_id) const;
  [[nodiscard]] std::span<const BoxReward> boxes() const { return boxes_; }
  [[nodiscard]] std::span<const RewardEntry> entries(
      const ReactorReward& reactor) const {
    return std::span(entries_).subspan(reactor.first_entry,
                                       reactor.entry_count);
  }
  [[nodiscard]] std::span<const GlobalReward> globals() const {
    return globals_;
  }
  [[nodiscard]] size_t entry_count() const { return entries_.size(); }
  // The mob table entries that may drop the item, by mob id. No globals
  [[nodiscard]] std::span<const ItemDropper> GetDroppers(int32_t item_id) const;

 private:
  std::vector<MobReward> mobs_;
  std::vector<ReactorReward> reactors_;
  std::vector<BoxReward> boxes_;
  std::vector<RewardEntry> entries_;
  std::vector<GlobalReward> globals_;
  std::vector<ItemDropper> droppers_;
};

// Item.wz spec/itemupbyitem: which drops an ItemUpByItem buff raises
enum class ItemUpByItemType : int32_t {
  kNone = 0,
  kAll = 1,
  // Only the item spec/itemCode names
  kItemCode = 2,
  // Only items whose id / 10000 is spec/itemRange
  kItemRange = 3,
  // Every item of a mob that is not a boss
  kNotBoss = 4,
};

// An ItemUpByItem buff, scoped by the item that set it
struct ItemUpBonus {
  int32_t rate = 0;
  ItemUpByItemType type = ItemUpByItemType::kNone;
  // spec/itemCode or spec/itemRange
  int32_t code = 0;
};

struct ItemDropRateRange {
  int32_t first = 0;
  int32_t last = 0;
  int32_t rate = 0;
};

struct RandomItemReward {
  std::span<const int32_t> items;
  int32_t prob = 0;
  bool boss_only = false;
};

struct FieldRewardModifiers {
  int32_t party_exp_rate = 0;
  int32_t drop_rate = 0;
  bool guaranteed_potential = false;
  std::vector<ItemDropRateRange> item_rates;
  std::vector<RandomItemReward> random_items;
};

struct RewardRates {
  int32_t drop_rate = 1;
  int32_t meso_rate = 1;
  // Percent added to every item chance of the kill
  int32_t drop_bonus_r = 0;
  // Percent added to the meso amount
  int32_t meso_bonus_r = 0;
  ItemUpBonus item_up;
  const FieldRewardModifiers* field = nullptr;
};

// What one user's buffs, passives and item options add to a kill, in percent
struct UserRewardBonus {
  // ExpBuffRate past 100 and PlusExpRate
  int32_t potion_exp_r = 0;
  // PassiveSkillData expR
  int32_t passive_exp_r = 0;
  // IndieEXP and HolySymbol
  int32_t buff_exp_r = 0;
  // Item option incEXPr
  int32_t item_option_exp_r = 0;
  // The best active EXP coupon, which GetUserRewardBonus leaves at 0
  int32_t item_exp_r = 0;
  // MesoUpByItem, DropRate, PassiveSkillData mesoR and incMesoProp
  int32_t meso_r = 0;
  // DropRate and item option incRewardProp
  int32_t drop_r = 0;
  ItemUpBonus item_up;
};

// Pure. The stats of the user who earns the EXP or owns the drops
[[nodiscard]] UserRewardBonus GetUserRewardBonus(
    const stat::TemporaryStats& temporary, const stat::PassiveSkillData& psd,
    const stat::SecondaryStat& secondary);

// The rates of a kill whose drops go to the user with this bonus
[[nodiscard]] RewardRates MakeRewardRates(int32_t drop_rate, int32_t meso_rate,
                                          const UserRewardBonus& bonus);

// The EXP each bonus adds to a share: its percent of the base
struct ExpBonus {
  int32_t potion = 0;
  int32_t passive = 0;
  int32_t buff = 0;
  int32_t item_option = 0;
  int32_t item = 0;

  [[nodiscard]] int64_t Total() const {
    return int64_t{potion} + passive + buff + item_option + item;
  }
};

[[nodiscard]] ExpBonus GetExpBonus(int64_t base, const UserRewardBonus& bonus);

[[nodiscard]] int32_t CalculateMobMaplePoints(int32_t level, int64_t max_hp,
                                              int32_t pd_rate);
// Symmetric around average, so the mean award stays the catalog average
[[nodiscard]] int32_t RollMobMaplePoints(int32_t average,
                                         int32_t spread_percent,
                                         util::Rng& rng);

// A user in the field who may share a kill's EXP and Maple Points
struct ExpSharer {
  uint32_t character_id = 0;
  // 0 when not in a party
  uint32_t party_id = 0;
  int32_t level = 0;
  // 0 for a party member who did not attack
  int64_t damage = 0;
};

struct ExpShare {
  uint32_t character_id = 0;
  int64_t exp = 0;
  // Shown as StringPool 4547 "Bonus EXP for PARTY (+%d)"
  int64_t party_bonus_exp = 0;
};

// The share of a mob's EXP its damage earns, at least 1 for any damage
[[nodiscard]] int64_t GetDamageExpShare(int64_t mob_exp, int64_t damage,
                                        int64_t max_hp);

// Pure. The Big Bang split: each party's damage share goes to its members
[[nodiscard]] size_t DistributeMobExp(int64_t mob_exp, int64_t max_hp,
                                      int32_t mob_level,
                                      std::span<const ExpSharer> sharers,
                                      std::span<ExpShare> out,
                                      int32_t party_exp_rate = 0);

struct MobMaplePointRule {
  int32_t spread_percent = 0;
  // A paid party member's average, in percent of the mob's
  int32_t party_share_percent = 0;
  // The top damager's bonus for each paid party member
  int32_t party_bonus_percent = 0;
  int32_t party_bonus_max_percent = 0;
};

struct MaplePointShare {
  uint32_t character_id = 0;
  int32_t amount = 0;
};

// The top damager, then each other member of its party in sharers
[[nodiscard]] size_t DistributeMobMaplePoints(
    int32_t average, std::span<const ExpSharer> sharers,
    const MobMaplePointRule& rule, util::Rng* rng,
    std::span<MaplePointShare> out);

// One rolled drop. meso is set for a meso drop, item_id otherwise
struct RewardRoll {
  int32_t item_id = 0;
  int32_t count = 0;
  int32_t meso = 0;
  uint16_t quest_id = 0;
  int32_t period_minutes = 0;
};

// What one kill drops, in table order, meso first
struct RewardRollList {
  std::array<RewardRoll, constants::kMaxRewardsPerKill> rolls{};
  size_t size = 0;

  [[nodiscard]] std::span<const RewardRoll> view() const {
    return std::span(rolls).first(size);
  }
};

// The server meso rule for a mob without a meso entry
[[nodiscard]] std::optional<MesoReward> GetMesoRule(const wz::MobTemplate& mob);

// Steal's item: one of the mob's item entries by prob, no quest or card
[[nodiscard]] std::optional<RewardRoll> RollStealItem(const RewardInfo& info,
                                                      int32_t mob_id,
                                                      util::Rng& rng);

// Pure. A quest entry rolls only when active_quests holds its quest
void Roll(const RewardInfo& info, const wz::MobTemplate& mob,
          const RewardRates& rates, std::span<const uint16_t> active_quests,
          util::Rng& rng, RewardRollList& out);

struct ReactorRollBoost {
  int32_t drop_rate_percent = 0;
  int32_t extra_count = 0;
  int32_t extra_count_prob = 0;
};

// A quest entry rolls only when active_quests holds its quest
void RollReactor(const RewardInfo& info, int32_t reactor_id,
                 const ReactorRollBoost& boost,
                 std::span<const uint16_t> active_quests, util::Rng& rng,
                 RewardRollList& out);

struct RewardLoadError {
  std::string path;
  int32_t line = 0;
  std::string key;
  std::string message;

  [[nodiscard]] std::string ToString() const;
};

struct RewardLoadResult {
  std::shared_ptr<const RewardInfo> info = std::make_shared<const RewardInfo>();
  std::vector<RewardLoadError> errors;
};

// data/reward under LONEMS_DATA_DIR, or LONEMS_REWARD_DIR
[[nodiscard]] std::filesystem::path RewardRootFromEnvironment();

[[nodiscard]] RewardLoadResult LoadRewardInfo(
    const std::filesystem::path& root);

}  // namespace lonems::game::reward

#endif  // LONEMS_GAME_REWARD_REWARD_H_
