#include "game/skill/party_aura.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kConduitAreaBuff =
    SkillIdValue(SkillId::kFlameWizard4BurningConduit);
constexpr int32_t kBellflowerAreaBuff =
    SkillIdValue(SkillId::kKanna4BellflowerBarrier);
constexpr std::array kPartyAreaBuffReasons = {kConduitAreaBuff,
                                              kBellflowerAreaBuff};

struct PartyAreaSource {
  field::AffectedAreaRect rect;
  stat::TemporaryStatClock::time_point expires;
  uint32_t owner_id;
  uint32_t party_id;
  int32_t level;
  int32_t value;
  int32_t booster;
};

bool HasAreaStat(const user::User& user, const int32_t reason,
                 const stat::CharacterTemporaryStat stat, const int32_t value,
                 const stat::TemporaryStatClock::time_point expires) {
  return std::ranges::any_of(user.buffs().temporary_stats().entries(),
                             [&](const stat::TemporaryStatEntry& entry) {
                               return entry.stat == stat &&
                                      entry.reason == reason &&
                                      entry.value == value &&
                                      entry.expire == expires;
                             });
}

void ClearAreaBuff(user::User& user, const int32_t reason) {
  if (std::ranges::contains(user.buffs().temporary_stats().entries(), reason,
                            &stat::TemporaryStatEntry::reason)) {
    user.buffs().ResetTemporaryStat(reason);
  }
}

void ApplyPartyAreaSource(user::User& target, const wz::SkillEntry& skill,
                          const PartyAreaSource& source,
                          const stat::TemporaryStatClock::time_point now) {
  using Stat = stat::CharacterTemporaryStat;
  const bool conduit = skill.skill_id() == kConduitAreaBuff;
  const Stat primary = conduit ? Stat::kIndieDamR : Stat::kIndieBDR;
  if (HasAreaStat(target, skill.skill_id(), primary, source.value,
                  source.expires) &&
      (!conduit || HasAreaStat(target, skill.skill_id(), Stat::kIndieBooster,
                               source.booster, source.expires))) {
    return;
  }
  std::array<stat::TemporaryStatEntry, 2> entries;
  entries.front() =
      MakeSkillTemporaryStat(primary, source.value, skill, source.level, now);
  if (conduit) {
    entries.back() = MakeSkillTemporaryStat(Stat::kIndieBooster, source.booster,
                                            skill, source.level, now);
  }
  auto stats = std::span(entries).first(conduit ? entries.size() : 1);
  for (auto& entry : stats) {
    entry.expire = source.expires;
    entry.duration_ms = static_cast<int32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(source.expires -
                                                              now)
            .count());
  }
  target.buffs().SetTemporaryStat(stats);
}

const PartyAreaSource* BestPartyAreaSource(
    const user::User& target, const std::span<const PartyAreaSource> sources) {
  if (target.dead()) {
    return nullptr;
  }
  const field::FieldPoint point{.x = target.position().x,
                                .y = target.position().y};
  const uint32_t party_id = target.party().party_members().party_id;
  const PartyAreaSource* best = nullptr;
  for (const auto& source : sources) {
    if (source.owner_id != target.character_id() &&
        (party_id == 0 || source.party_id != party_id)) {
      continue;
    }
    if (source.rect.Contains(point) &&
        (best == nullptr || std::tie(source.value, source.expires) >
                                std::tie(best->value, best->expires))) {
      best = &source;
    }
  }
  return best;
}

}  // namespace

bool IsPartyAreaBuff(const int32_t skill_id) {
  return std::ranges::contains(kPartyAreaBuffReasons, skill_id);
}

void ClearPartyAreaBuffs(user::User& user) {
  for (const int32_t reason : kPartyAreaBuffReasons) {
    ClearAreaBuff(user, reason);
  }
}

void SyncPartyAreaBuffs(const field::AffectedAreaPool& pool,
                        const field::UserPool& users,
                        const stat::TemporaryStatClock::time_point now) {
  for (const int32_t reason : kPartyAreaBuffReasons) {
    const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(reason);
    if (skill == nullptr) {
      continue;
    }
    std::array<PartyAreaSource, constants::kMaxAreasPerField> sources;
    size_t count = 0;
    for (const auto& area : pool.areas()) {
      if (area.skill_id != reason || area.expires <= now) {
        continue;
      }
      const user::User* owner = users.Find(area.owner_id);
      if (owner == nullptr) {
        continue;
      }
      const auto data = skill->GetLevelData(area.level);
      const int32_t value =
          reason == kConduitAreaBuff
              ? data.indie_dam_r()
              : data.bd_r() +
                    LearnedValue(*owner,
                                 SkillId::kKanna4BellflowerBarrierBossRush,
                                 &wz::SkillLevelData::bd_r);
      sources[count++] = {.rect = area.rect,
                          .expires = area.expires,
                          .owner_id = area.owner_id,
                          .party_id = owner->party().party_members().party_id,
                          .level = area.level,
                          .value = value,
                          .booster = data.indie_booster()};
    }
    for (user::User* target : users.users()) {
      if (const auto* source =
              BestPartyAreaSource(*target, std::span(sources).first(count))) {
        ApplyPartyAreaSource(*target, *skill, *source, now);
      } else {
        ClearAreaBuff(*target, reason);
      }
    }
  }
}

const stat::TemporaryStatEntry* FindCasterAura(const user::User& user,
                                               const PartyAuraSpec& spec) {
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(spec.stat);
  return aura != nullptr && aura->extra[spec.mode_extra] == spec.caster_value
             ? aura
             : nullptr;
}

const stat::TemporaryStatEntry* FindMemberAura(const user::User& user,
                                               const PartyAuraSpec& spec) {
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(spec.stat);
  return aura != nullptr && aura->extra[spec.mode_extra] == spec.member_value
             ? aura
             : nullptr;
}

bool IsInPartyAura(const user::User& caster, const user::User& member,
                   const wz::SkillLevelData& data) {
  if (caster.dead() || member.dead() || caster.field() == nullptr ||
      caster.field() != member.field() ||
      !caster.party().party_members().FindSlot(member.character_id()) ||
      !member.party().party_members().FindSlot(caster.character_id())) {
    return false;
  }
  const user::FieldPosition& from = caster.position();
  return IsInPartySkillRange(
      data, {.x = from.x, .y = from.y}, (from.move_action & 1) != 0,
      {.x = member.position().x, .y = member.position().y});
}

void SyncPartyAuraMembers(const user::User& caster, const PartyAuraSpec& spec,
                          const wz::SkillLevelData& data,
                          const PartyAuraApply apply) {
  const field::Field* field = caster.field();
  if (field == nullptr || caster.party().party_members().party_id == 0) {
    return;
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    if (member_id == 0 || member_id == caster.character_id()) {
      continue;
    }
    user::User* member = field->user_pool().Find(member_id);
    if (member == nullptr ||
        member->buffs().temporary_stats().IsSet(spec.stat) ||
        !IsInPartyAura(caster, *member, data)) {
      continue;
    }
    apply(*member, caster);
  }
}

const user::User* FindPartyAuraCaster(const user::User& member,
                                      const PartyAuraSpec& spec) {
  const stat::TemporaryStatEntry* copy = FindMemberAura(member, spec);
  const field::Field* field = member.field();
  if (copy == nullptr || field == nullptr) {
    return nullptr;
  }
  const user::User* caster = field->user_pool().Find(
      static_cast<uint32_t>(copy->extra[spec.caster_extra]));
  if (caster == nullptr) {
    return nullptr;
  }
  const stat::TemporaryStatEntry* aura = FindCasterAura(*caster, spec);
  return aura != nullptr && aura->reason == copy->reason ? caster : nullptr;
}

void EndPartyAuraCopies(const user::User& caster, const PartyAuraSpec& spec,
                        const int32_t reason) {
  const field::Field* field = caster.field();
  if (field == nullptr) {
    return;
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    user::User* member = member_id == 0 || member_id == caster.character_id()
                             ? nullptr
                             : field->user_pool().Find(member_id);
    if (member == nullptr) {
      continue;
    }
    const stat::TemporaryStatEntry* copy = FindMemberAura(*member, spec);
    if (copy != nullptr && copy->reason == reason &&
        static_cast<uint32_t>(copy->extra[spec.caster_extra]) ==
            caster.character_id()) {
      member->buffs().ResetTemporaryStat(reason);
    }
  }
}

}  // namespace lonems::game::skill
