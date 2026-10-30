#include "game/character/character_stat.h"

#include <cstdint>
#include <span>
#include <string>

#include "game/job/job.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::game::character {

int32_t ExtendSp::total_sp() const {
  int32_t total = 0;
  for (const SpSet& set : std::span(sp_sets).first(count)) {
    total += set.sp;
  }
  return total;
}

void ExtendSp::Encode(net::OutPacket& packet) const {
  packet.Encode1(count);
  for (const SpSet& set : std::span(sp_sets).first(count)) {
    packet.Encode1(set.job_level);
    packet.Encode4(static_cast<uint32_t>(set.sp));
  }
}

void ExtendSp::Decode(net::InPacket& packet) {
  const uint8_t decoded = packet.Decode1();
  count = 0;
  for (uint8_t i = 0; i < decoded; ++i) {
    const SpSet set{.job_level = packet.Decode1(),
                    .sp = static_cast<int32_t>(packet.Decode4())};
    if (count < sp_sets.size()) {
      sp_sets[count++] = set;
    }
  }
}

void NonCombatStatDayLimit::Encode(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(charisma));
  packet.Encode2(static_cast<uint16_t>(insight));
  packet.Encode2(static_cast<uint16_t>(will));
  packet.Encode2(static_cast<uint16_t>(craft));
  packet.Encode2(static_cast<uint16_t>(sense));
  packet.Encode2(static_cast<uint16_t>(charm));
  packet.Encode1(charm_by_cash_pr);
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(last_update_charm_by_cash_pr)));
}

void NonCombatStatDayLimit::Decode(net::InPacket& packet) {
  charisma = static_cast<int16_t>(packet.Decode2());
  insight = static_cast<int16_t>(packet.Decode2());
  will = static_cast<int16_t>(packet.Decode2());
  craft = static_cast<int16_t>(packet.Decode2());
  sense = static_cast<int16_t>(packet.Decode2());
  charm = static_cast<int16_t>(packet.Decode2());
  charm_by_cash_pr = packet.Decode1();
  last_update_charm_by_cash_pr =
      util::FromFileTime(static_cast<int64_t>(packet.Decode8()));
}

void CharacterCard::Encode(net::OutPacket& packet) const {
  for (const Card& card : cards) {
    packet.Encode4(card.character_id);
    packet.Encode1(card.level);
    packet.Encode4(static_cast<uint32_t>(card.job));
  }
}

void CharacterCard::Decode(net::InPacket& packet) {
  for (Card& card : cards) {
    card.character_id = packet.Decode4();
    card.level = packet.Decode1();
    card.job = static_cast<int32_t>(packet.Decode4());
  }
}

// ftAlbaStartTime and stAccount_LastLogout are read high dword first
void CharacterStat::Encode(net::OutPacket& packet,
                           const CharacterCard& card) const {
  packet.Encode4(character_id);
  packet.EncodeFixedStr(character_name, kCharacterNameLength);
  packet.Encode1(gender);
  packet.Encode1(skin);
  packet.Encode4(static_cast<uint32_t>(face));
  packet.Encode4(static_cast<uint32_t>(hair));
  packet.Encode1(mix_base_hair_color);
  packet.Encode1(mix_add_hair_color);
  packet.Encode1(mix_hair_base_prob);
  packet.Encode1(level);
  packet.Encode2(static_cast<uint16_t>(job));
  packet.Encode2(static_cast<uint16_t>(str));
  packet.Encode2(static_cast<uint16_t>(dex));
  packet.Encode2(static_cast<uint16_t>(int_));
  packet.Encode2(static_cast<uint16_t>(luk));
  packet.Encode4(static_cast<uint32_t>(hp));
  packet.Encode4(static_cast<uint32_t>(max_hp));
  packet.Encode4(static_cast<uint32_t>(mp));
  packet.Encode4(static_cast<uint32_t>(max_mp));
  packet.Encode2(static_cast<uint16_t>(ap));
  if (job::IsExtendSpJob(job)) {
    extend_sp.Encode(packet);
  } else {
    packet.Encode2(static_cast<uint16_t>(sp));
  }
  packet.Encode8(static_cast<uint64_t>(exp));
  packet.Encode4(static_cast<uint32_t>(pop));
  packet.Encode4(static_cast<uint32_t>(wp));
  packet.Encode4(static_cast<uint32_t>(temp_exp));
  packet.Encode4(pos_map);
  packet.Encode1(portal);
  packet.Encode4(static_cast<uint32_t>(unknown_258));
  packet.Encode2(static_cast<uint16_t>(sub_job));
  if (job::HasDefFaceAcc(job)) {
    packet.Encode4(static_cast<uint32_t>(def_face_acc));
  }
  packet.Encode1(fatigue);
  packet.Encode4(static_cast<uint32_t>(last_fatigue_update_time));
  packet.Encode4(static_cast<uint32_t>(charisma_exp));
  packet.Encode4(static_cast<uint32_t>(insight_exp));
  packet.Encode4(static_cast<uint32_t>(will_exp));
  packet.Encode4(static_cast<uint32_t>(craft_exp));
  packet.Encode4(static_cast<uint32_t>(sense_exp));
  packet.Encode4(static_cast<uint32_t>(charm_exp));
  day_limit.Encode(packet);
  packet.Encode4(static_cast<uint32_t>(pvp_exp));
  packet.Encode1(pvp_grade);
  packet.Encode4(static_cast<uint32_t>(pvp_point));
  packet.Encode1(pvp_mode_level);
  packet.Encode1(pvp_mode_type);
  packet.Encode4(static_cast<uint32_t>(event_point));
  packet.Encode1(alba_activity_id);
  const auto alba_start =
      static_cast<uint64_t>(util::ToFileTime(alba_start_time));
  packet.Encode4(static_cast<uint32_t>(alba_start >> 32U));
  packet.Encode4(static_cast<uint32_t>(alba_start));
  packet.Encode4(static_cast<uint32_t>(alba_duration));
  packet.Encode1(alba_special_reward ? 1 : 0);
  card.Encode(packet);
  const auto last_logout =
      static_cast<uint64_t>(util::ToFileTime(account_last_logout));
  packet.Encode4(static_cast<uint32_t>(last_logout >> 32U));
  packet.Encode4(static_cast<uint32_t>(last_logout));
}

void CharacterStat::Decode(net::InPacket& packet, CharacterCard& card) {
  character_id = packet.Decode4();
  character_name = std::string(packet.DecodeFixedStr(kCharacterNameLength));
  gender = packet.Decode1();
  skin = packet.Decode1();
  face = static_cast<int32_t>(packet.Decode4());
  hair = static_cast<int32_t>(packet.Decode4());
  mix_base_hair_color = packet.Decode1();
  mix_add_hair_color = packet.Decode1();
  mix_hair_base_prob = packet.Decode1();
  level = packet.Decode1();
  job = static_cast<int16_t>(packet.Decode2());
  str = static_cast<int16_t>(packet.Decode2());
  dex = static_cast<int16_t>(packet.Decode2());
  int_ = static_cast<int16_t>(packet.Decode2());
  luk = static_cast<int16_t>(packet.Decode2());
  hp = static_cast<int32_t>(packet.Decode4());
  max_hp = static_cast<int32_t>(packet.Decode4());
  mp = static_cast<int32_t>(packet.Decode4());
  max_mp = static_cast<int32_t>(packet.Decode4());
  ap = static_cast<int16_t>(packet.Decode2());
  if (job::IsExtendSpJob(job)) {
    sp = 0;
    extend_sp.Decode(packet);
  } else {
    sp = static_cast<int16_t>(packet.Decode2());
    extend_sp = {};
  }
  exp = static_cast<int64_t>(packet.Decode8());
  pop = static_cast<int32_t>(packet.Decode4());
  wp = static_cast<int32_t>(packet.Decode4());
  temp_exp = static_cast<int32_t>(packet.Decode4());
  pos_map = packet.Decode4();
  portal = packet.Decode1();
  unknown_258 = static_cast<int32_t>(packet.Decode4());
  sub_job = static_cast<int16_t>(packet.Decode2());
  def_face_acc =
      job::HasDefFaceAcc(job) ? static_cast<int32_t>(packet.Decode4()) : 0;
  fatigue = packet.Decode1();
  last_fatigue_update_time = static_cast<int32_t>(packet.Decode4());
  charisma_exp = static_cast<int32_t>(packet.Decode4());
  insight_exp = static_cast<int32_t>(packet.Decode4());
  will_exp = static_cast<int32_t>(packet.Decode4());
  craft_exp = static_cast<int32_t>(packet.Decode4());
  sense_exp = static_cast<int32_t>(packet.Decode4());
  charm_exp = static_cast<int32_t>(packet.Decode4());
  day_limit.Decode(packet);
  pvp_exp = static_cast<int32_t>(packet.Decode4());
  pvp_grade = packet.Decode1();
  pvp_point = static_cast<int32_t>(packet.Decode4());
  pvp_mode_level = packet.Decode1();
  pvp_mode_type = packet.Decode1();
  event_point = static_cast<int32_t>(packet.Decode4());
  alba_activity_id = packet.Decode1();
  const uint64_t alba_high = packet.Decode4();
  const uint64_t alba_low = packet.Decode4();
  alba_start_time =
      util::FromFileTime(static_cast<int64_t>((alba_high << 32U) | alba_low));
  alba_duration = static_cast<int32_t>(packet.Decode4());
  alba_special_reward = packet.Decode1() != 0;
  card.Decode(packet);
  const uint64_t logout_high = packet.Decode4();
  const uint64_t logout_low = packet.Decode4();
  account_last_logout = util::FromFileTime(
      static_cast<int64_t>((logout_high << 32U) | logout_low));
}

void CharacterStat::EncodeChangeStat(net::OutPacket& packet,
                                     const uint64_t flags,
                                     const CharacterCard& card) const {
  packet.Encode8(flags);
  if ((flags & cs::kSkin) != 0) {
    packet.Encode1(skin);
  }
  if ((flags & cs::kFace) != 0) {
    packet.Encode4(static_cast<uint32_t>(face));
  }
  if ((flags & cs::kHair) != 0) {
    packet.Encode4(static_cast<uint32_t>(hair));
  }
  if ((flags & cs::kLev) != 0) {
    packet.Encode1(level);
  }
  if ((flags & cs::kJob) != 0) {
    packet.Encode2(static_cast<uint16_t>(job));
    packet.Encode2(static_cast<uint16_t>(sub_job));
  }
  if ((flags & cs::kStr) != 0) {
    packet.Encode2(static_cast<uint16_t>(str));
  }
  if ((flags & cs::kDex) != 0) {
    packet.Encode2(static_cast<uint16_t>(dex));
  }
  if ((flags & cs::kInt) != 0) {
    packet.Encode2(static_cast<uint16_t>(int_));
  }
  if ((flags & cs::kLuk) != 0) {
    packet.Encode2(static_cast<uint16_t>(luk));
  }
  if ((flags & cs::kHp) != 0) {
    packet.Encode4(static_cast<uint32_t>(hp));
  }
  if ((flags & cs::kMhp) != 0) {
    packet.Encode4(static_cast<uint32_t>(max_hp));
  }
  if ((flags & cs::kMp) != 0) {
    packet.Encode4(static_cast<uint32_t>(mp));
  }
  if ((flags & cs::kMmp) != 0) {
    packet.Encode4(static_cast<uint32_t>(max_mp));
  }
  if ((flags & cs::kAp) != 0) {
    packet.Encode2(static_cast<uint16_t>(ap));
  }
  if ((flags & cs::kSp) != 0) {
    if (job::IsExtendSpJob(job)) {
      extend_sp.Encode(packet);
    } else {
      packet.Encode2(static_cast<uint16_t>(sp));
    }
  }
  if ((flags & cs::kExp) != 0) {
    packet.Encode8(static_cast<uint64_t>(exp));
  }
  if ((flags & cs::kPop) != 0) {
    packet.Encode4(static_cast<uint32_t>(pop));
  }
  if ((flags & cs::kMoney) != 0) {
    packet.Encode8(static_cast<uint64_t>(money));
  }
  if ((flags & cs::kFatigue) != 0) {
    packet.Encode1(fatigue);
  }
  if ((flags & cs::kCharismaExp) != 0) {
    packet.Encode4(static_cast<uint32_t>(charisma_exp));
  }
  if ((flags & cs::kInsightExp) != 0) {
    packet.Encode4(static_cast<uint32_t>(insight_exp));
  }
  if ((flags & cs::kWillExp) != 0) {
    packet.Encode4(static_cast<uint32_t>(will_exp));
  }
  if ((flags & cs::kCraftExp) != 0) {
    packet.Encode4(static_cast<uint32_t>(craft_exp));
  }
  if ((flags & cs::kSenseExp) != 0) {
    packet.Encode4(static_cast<uint32_t>(sense_exp));
  }
  if ((flags & cs::kCharmExp) != 0) {
    packet.Encode4(static_cast<uint32_t>(charm_exp));
  }
  if ((flags & cs::kNcsLimit) != 0) {
    day_limit.Encode(packet);
  }
  if ((flags & cs::kAlba) != 0) {
    packet.Encode1(alba_activity_id);
    const auto alba_start =
        static_cast<uint64_t>(util::ToFileTime(alba_start_time));
    packet.Encode4(static_cast<uint32_t>(alba_start >> 32U));
    packet.Encode4(static_cast<uint32_t>(alba_start));
    packet.Encode4(static_cast<uint32_t>(alba_duration));
    packet.Encode1(alba_special_reward ? 1 : 0);
  }
  if ((flags & cs::kCharCard) != 0) {
    card.Encode(packet);
  }
  if ((flags & cs::kPvp) != 0) {
    packet.Encode4(static_cast<uint32_t>(pvp_exp));
    packet.Encode1(pvp_grade);
    packet.Encode4(static_cast<uint32_t>(pvp_point));
  }
  if ((flags & cs::kPvpModeLevel) != 0) {
    packet.Encode1(pvp_mode_level);
    packet.Encode1(pvp_mode_type);
  }
  if ((flags & cs::kEventPoint) != 0) {
    packet.Encode4(static_cast<uint32_t>(event_point));
  }
}

void CharacterStat::EncodeChangeMixHairStat(net::OutPacket& packet) const {
  packet.Encode1(mix_base_hair_color);
  packet.Encode1(mix_add_hair_color);
  packet.Encode1(mix_hair_base_prob);
}

}  // namespace lonems::game::character
