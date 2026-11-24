#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/timed_record.h"
#include "game/donor/donor.h"
#include "game/job/job.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/skill_id.h"
#include "net/client_socket.h"
#include "net/packets/key_mapped/key_mapped_packet.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/key_mapped_data.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_stat.h"
#include "user/user.h"

namespace lonems::game::donor {
namespace {

constexpr auto kPurchasedSkillKeys = std::to_array<std::string_view>(
    {"donor_bless", "donor_teleport", "donor_hyper_body"});

using skill::SkillId;
constexpr auto kPurchasedSkillIds =
    std::to_array<SkillId>({SkillId::kSuperGmBless, SkillId::kMagicianTeleport,
                            SkillId::kSuperGmHyperBody});
constexpr uint16_t kPurchasedSkillsQuest = 65490;
constexpr std::string_view kPurchasedSkillsKey = "skills";

uint8_t PurchaseBit(const PurchasedSkill skill) {
  return static_cast<uint8_t>(1U << std::to_underlying(skill));
}

void ReplaceLegacySkill(user::User& user, const PurchasedSkill offer) {
  auto& data = user.mutable_character_data();
  if (offer == PurchasedSkill::kTeleport) {
    const int32_t old_id = skill::SkillIdValue(SkillId::kCommon2EtherPulse);
    const auto* record = data.GetSkillRecord(old_id);
    if (record != nullptr && record->level == 1 && record->master_level == 0 &&
        record->date_expire == 0 && data.RemoveSkillRecord(old_id) &&
        data.GetSkillRecord(old_id) == nullptr) {
      user.mutable_key_mapped().ReplaceSkill(old_id, PurchasedSkillId(offer));
    }
    return;
  }
  const auto decent = offer == PurchasedSkill::kBless
                          ? skill::DecentSkill::kAdvancedBlessing
                          : skill::DecentSkill::kHyperBody;
  const auto old_id =
      skill::GetDecentSkillOfJob(data.character_stat().job, decent);
  const bool equipped = user.stat().EquippedDecentLevel(decent) > 0;
  for (size_t count = data.skill_records().size(); count > 0; --count) {
    const auto& record = data.skill_records()[count - 1];
    if ((!equipped || record.skill_id != old_id) && record.level == 1 &&
        record.master_level == 0 && record.date_expire == 0 &&
        skill::GetDecentSkill(record.skill_id) == decent) {
      data.RemoveSkillRecord(record.skill_id);
    }
  }
  user.mutable_key_mapped().ReplaceUnavailableDecentSkills(
      data, decent, PurchasedSkillId(offer), equipped ? old_id : 0);
}

void RefreshPurchasedSkills(user::User& user) {
  uint8_t mask = 0;
  const auto now = std::chrono::system_clock::now();
  auto& data = user.mutable_character_data();
  for (auto& row : data.mutable_records().timed_records) {
    if (row.period_kind !=
            std::to_underlying(character::TimedRecordPeriod::kLifetime) ||
        !character::IsLiveTimedRecord(row, now) ||
        row.value < kPurchasedSkillReceipt) {
      continue;
    }
    const auto offer = FindPurchasedSkill(row.record_key.view());
    if (!offer) {
      continue;
    }
    mask |= PurchaseBit(*offer);
    if (row.value != kPurchasedSkillReceipt) {
      ReplaceLegacySkill(user, *offer);
      row.value = kPurchasedSkillReceipt;
      user.MarkDirty();
    }
  }
  user.donor().purchased_skills = mask;
  const auto old = data.GetQuestEx(kPurchasedSkillsQuest, kPurchasedSkillsKey);
  const char digit = static_cast<char>('0' + mask);
  const std::string_view value(&digit, 1);
  if (old == value || (old.empty() && mask == 0)) {
    return;
  }
  if (user.field() != nullptr && user.has_socket()) {
    user.quests().SetQuestEx(kPurchasedSkillsQuest, kPurchasedSkillsKey, value);
  } else {
    std::ignore =
        data.SetQuestEx(kPurchasedSkillsQuest, kPurchasedSkillsKey, value);
    user.MarkDirty();
  }
}

}  // namespace

std::optional<PurchasedSkill> FindPurchasedSkill(const std::string_view key) {
  const auto* const it = std::ranges::find(kPurchasedSkillKeys, key);
  if (it == kPurchasedSkillKeys.end()) {
    return std::nullopt;
  }
  return static_cast<PurchasedSkill>(it - kPurchasedSkillKeys.begin());
}

bool OwnsPurchasedSkill(user::User& user, const PurchasedSkill skill) {
  if (!user.donor().purchased_skills) {
    RefreshPurchasedSkills(user);
  }
  return (user.donor().purchased_skills.value_or(0) & PurchaseBit(skill)) != 0;
}

bool HasPermanentSkill(const user::User& user, const PurchasedSkill offer) {
  const auto& data = user.character_data();
  const int32_t id = PurchasedSkillId(offer);
  const auto* record = data.GetSkillRecord(id);
  if (record == nullptr || record->level <= 0 || record->date_expire != 0) {
    return false;
  }
  return !std::ranges::contains(data.records().steal_memories, id,
                                &character::StealMemory::skill_id);
}

int32_t PurchasedSkillId(const PurchasedSkill offer) {
  return skill::SkillIdValue(kPurchasedSkillIds.at(std::to_underlying(offer)));
}

// FUNCKEY_MAPPED::Decode 0x6B4AE0 accepts any active skill, whatever its root
bool BindPurchasedSkill(user::User& user, const PurchasedSkill offer,
                        const size_t key) {
  const int32_t id = PurchasedSkillId(offer);
  const auto* record = user.character_data().GetSkillRecord(id);
  if (key == 0 || key >= user::kShortcutNo || record == nullptr ||
      record->level <= 0 || !OwnsPurchasedSkill(user, offer)) {
    return false;
  }
  const user::FuncKeyMapped mapped{.type = user::FuncKeyType::kSkill, .id = id};
  const std::optional<size_t> layout = skill::GetFuncKeyLayout(user);
  user::FuncKeyMappedMan& man = user.mutable_key_mapped().func_key_mapped_man;
  for (size_t index = 0; index < user::kShortcutNo; ++index) {
    if (index != key && man.func_key_mapped[index] == mapped) {
      man.SetFuncKeyMapped(index, user::FuncKeyMapped{}, layout);
    }
  }
  man.SetFuncKeyMapped(key, mapped, layout);
  user.MarkDirty();
  user.socket().SendPacket(net::packets::key_mapped::FuncKeyMappedInit(
      man, job::IsBeastTamerJob(user.character_data().character_stat().job)));
  return true;
}

}  // namespace lonems::game::donor
