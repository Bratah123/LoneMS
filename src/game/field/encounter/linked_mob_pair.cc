#include "game/field/encounter/linked_mob_pair.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/encounter/encounter.h"
#include "game/field/encounter/mob_form_cycle.h"
#include "util/log.h"
#include "wz/mob_info.h"

namespace lonems::game::field {
namespace {

constexpr int64_t kLinkedPairPercent = 100;

[[nodiscard]] const wz::MobLinkInfo* LinkedPairInfo(const int32_t template_id) {
  const wz::MobTemplate* mob =
      template_id != 0 ? wz::MobInfo::Get().GetMobTemplate(template_id)
                       : nullptr;
  return mob != nullptr ? mob->link_mob() : nullptr;
}

[[nodiscard]] bool LinkedPairWindowHolds(const wz::MobLinkInfo& link,
                                         const int64_t hp,
                                         const int64_t max_hp) {
  if (max_hp <= 0) {
    return false;
  }
  const int64_t scaled = hp * kLinkedPairPercent;
  return scaled > int64_t{link.hp_trigger_off} * max_hp &&
         scaled <= int64_t{link.hp_trigger_on} * max_hp;
}

[[nodiscard]] std::optional<size_t> LinkedPartnerOf(const MobFormCycle& forms,
                                                    const size_t body) {
  if (body >= MobFormCycle::size()) {
    return std::nullopt;
  }
  const int32_t partner = forms.body(body).partner;
  if (partner < 0 || std::cmp_greater_equal(partner, MobFormCycle::size()) ||
      !forms.body(static_cast<size_t>(partner)).used) {
    return std::nullopt;
  }
  return static_cast<size_t>(partner);
}

}

void LinkedMobPair::Reset() { slots_ = {}; }

LinkDeath LinkedMobPair::OnDie(const EncounterContext& context,
                               const MobFormCycle& forms, const size_t body,
                               const int32_t dead_template,
                               const FieldClock::time_point now) {
  const std::optional<size_t> partner = LinkedPartnerOf(forms, body);
  if (!partner) {
    return LinkDeath::kNotLinked;
  }
  const FormBody& other = forms.body(*partner);
  if (slots_[*partner].pending || slots_[*partner].gone || other.dead) {
    return LinkDeath::kBothDead;
  }
  const wz::MobLinkInfo* dying = LinkedPairInfo(dead_template);
  const wz::MobLinkInfo* partner_link = LinkedPairInfo(other.live_template);
  const int64_t partner_hp = forms.CurrentHp(context, *partner);
  if (dying == nullptr || !dying->link_revive || partner_link == nullptr ||
      !LinkedPairWindowHolds(*partner_link, partner_hp, other.max_hp)) {
    slots_[body] = LinkSlot{.gone = true};
    return LinkDeath::kStaysDead;
  }
  const std::chrono::seconds delay(std::max(dying->revive_delay_s, 0));
  slots_[body] = LinkSlot{.revive_at = now + delay, .pending = true};
  return LinkDeath::kRevivePending;
}

std::optional<LinkRevive> LinkedMobPair::Step(
    EncounterContext& context, MobFormCycle& forms,
    const FieldClock::time_point now) {
  for (size_t index = 0; index < slots_.size(); ++index) {
    LinkSlot& slot = slots_[index];
    if (!slot.pending || now < slot.revive_at) {
      continue;
    }
    const std::optional<size_t> partner = LinkedPartnerOf(forms, index);
    const FormBody* other = partner ? &forms.body(*partner) : nullptr;
    const wz::MobLinkInfo* link =
        other != nullptr && !other->dead ? LinkedPairInfo(other->live_template)
                                         : nullptr;
    if (!partner || link == nullptr) {
      util::LogWarn("[Instance {}] linked pair: body {} has no living "
                    "partner with a linkMob to revive it, it stays dead",
                    context.instance_id(), index);
      slot = LinkSlot{.gone = true};
      continue;
    }
    const int64_t hp = forms.CurrentHp(context, *partner);
    if (!forms.Revive(context, index, link->mob, hp, other->next_transform,
                      other->return_at)) {
      slot.revive_at = now + constants::kFormStepDeferMs;
      continue;
    }
    slot = LinkSlot{};
    return LinkRevive{.body = index,
                      .template_id = link->mob,
                      .hp = hp,
                      .partner_template = other->live_template};
  }
  return std::nullopt;
}

void LinkedMobPair::OnBodyLeft(EncounterContext& context,
                               const MobFormCycle& forms, const size_t body) {
  const std::optional<size_t> partner = LinkedPartnerOf(forms, body);
  if (!partner) {
    return;
  }
  const FormBody& other = forms.body(*partner);
  if (other.dead || other.live == 0) {
    return;
  }
  if (!context.ShowMobHpTag(other.field_id, other.live)) {
    util::LogWarn("[Instance {}] linked pair: HP tag of object {} not queued",
                  context.instance_id(), other.live);
  }
}

bool LinkedMobPair::RevivePending(const size_t body) const {
  return body < slots_.size() && slots_[body].pending;
}

FieldClock::time_point LinkedMobPair::NextWake() const {
  FieldClock::time_point wake = FieldClock::time_point::max();
  for (const LinkSlot& slot : slots_) {
    if (slot.pending) {
      wake = std::min(wake, slot.revive_at);
    }
  }
  return wake;
}

}
