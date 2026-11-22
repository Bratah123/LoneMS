#include "game/mob/seperate_soul.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "util/find.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

size_t SeperateSoulLinks::dummy_count() const {
  return static_cast<size_t>(std::ranges::count_if(
      links(), [](const SeperateSoulLink& link) { return link.dummy != 0; }));
}

const SeperateSoulLink* SeperateSoulLinks::FindByBody(
    const uint32_t body) const {
  const std::span<const SeperateSoulLink> held = links();
  return util::FindPtr(held, body, &SeperateSoulLink::body);
}

bool SeperateSoulLinks::Add(const SeperateSoulLink& link) {
  if (full() || link.body == 0 || FindByBody(link.body) != nullptr) {
    return false;
  }
  links_[count_++] = link;
  return true;
}

uint32_t SeperateSoulLinks::TakeByBody(const uint32_t body) {
  const std::span<SeperateSoulLink> held = std::span(links_).first(count_);
  const auto found = std::ranges::find(held, body, &SeperateSoulLink::body);
  if (found == held.end()) {
    return 0;
  }
  const uint32_t dummy = found->dummy;
  *found = held.back();
  --count_;
  return dummy;
}

void SeperateSoulLinks::ForgetDummy(const uint32_t dummy) {
  if (dummy == 0) {
    return;
  }
  for (SeperateSoulLink& link : std::span(links_).first(count_)) {
    if (link.dummy == dummy) {
      link.dummy = 0;
    }
  }
}

uint32_t GetSeperateSoulBody(const Mob& mob) {
  const MobTemporaryStatEntry* soul =
      mob.GetTemporaryStat(MobStatFlag::kSeperateSoulC);
  return soul == nullptr
             ? 0
             : static_cast<uint32_t>(soul->extra[kSeperateSoulCBodyExtra]);
}

uint32_t GetSeperateSoulDummy(const Mob& mob) {
  const MobTemporaryStatEntry* soul =
      mob.GetTemporaryStat(MobStatFlag::kSeperateSoulP);
  return soul == nullptr
             ? 0
             : static_cast<uint32_t>(soul->extra[kSeperateSoulPDummyExtra]);
}

bool IsSeperateSoulDummy(const Mob& mob) {
  return GetSeperateSoulBody(mob) != 0;
}

bool IsSeperateSoulOriginal(const Mob& mob) {
  return GetSeperateSoulDummy(mob) != 0;
}

bool IsPosFixedTemplate(const wz::MobTemplate& mob_template) {
  return mob_template.move_ability() == wz::MobMoveAbility::kStop;
}

bool CanSeperateSoul(const Mob& mob) {
  return !IsPosFixedTemplate(mob.mob_template());
}

Mob Mob::MakeSeperateSoulDummy(const uint32_t gen_index) const {
  Mob dummy(
      *template_,
      MobSpawn{.x = x_, .y = y_, .foothold = foothold_, .flip = !facing_left()},
      gen_index);
  dummy.owned_template_ = owned_template_;
  dummy.has_forced_stat_ = has_forced_stat_;
  dummy.ref_image_mob_id_ = ref_image_mob_id_;
  dummy.SetElite(elite_grade(), elite_skills(), elite_type());
  dummy.MirrorHp(hp());
  return dummy;
}

MobTemporaryStatEntry MakeSeperateSoulC(const uint32_t body,
                                        const SeperateSoulSplit& split) {
  MobTemporaryStatEntry entry{.stat = MobStatFlag::kSeperateSoulC,
                              .value = 0,
                              .reason = split.skill_id,
                              .expire = split.end,
                              .extra = {}};
  entry.extra[kSeperateSoulCIntakeCutExtra] = split.intake_cut;
  entry.extra[kSeperateSoulCBodyExtra] = static_cast<int32_t>(body);
  entry.extra[kSeperateSoulCTimeExtra] = kUnreadSeperateSoulTime;
  entry.extra[kSeperateSoulCUnreadWExtra] = kUnreadSeperateSoulW;
  return entry;
}

MobTemporaryStatEntry MakeSeperateSoulP(const uint32_t dummy,
                                        const SeperateSoulSplit& split) {
  MobTemporaryStatEntry entry{.stat = MobStatFlag::kSeperateSoulP,
                              .value = 0,
                              .reason = split.skill_id,
                              .expire = split.end,
                              .extra = {},
                              .reward_bonus_r = 0,
                              .exp_bonus_r = split.exp_bonus_r};
  entry.extra[kSeperateSoulPActiveExtra] = kSeperateSoulPActive;
  entry.extra[kSeperateSoulPDummyExtra] = static_cast<int32_t>(dummy);
  entry.extra[kSeperateSoulPTimeExtra] = kUnreadSeperateSoulTime;
  entry.extra[kSeperateSoulPUnreadWExtra] = kUnreadSeperateSoulW;
  entry.extra[kSeperateSoulPSkillExtra] = split.skill_id;
  return entry;
}

}  // namespace lonems::game::mob
