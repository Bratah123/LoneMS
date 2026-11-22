#include "game/skill/party_aura.h"

#include <cstdint>

#include "game/field/field.h"
#include "game/skill/skill.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"

namespace lonems::game::skill {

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
