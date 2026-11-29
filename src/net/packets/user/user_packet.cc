#include "net/packets/user/user_packet.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/combat.h"
#include "game/constants/job/kanna_constants.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/rune_stone/rune_stone.h"
#include "game/skill/skill.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::user {

namespace {

// CUserLocal::OnSkillCooltimeSet 0x1499F20 reads this many (skill, s) pairs
constexpr uint32_t kOneSkillCooltime = 1;

// CUserLocal::OnSeverAckMobZoneStateChange 0x148BEA0 reads this u8, unused
constexpr uint8_t kMobZoneStateAck = 1;

// CUserLocal::SendBlinkLgihtEffectRequest 0x1532A10 writes 0, OnEffect drops it
constexpr uint8_t kUnusedSkillSpecialByte = 0;

// CUserLocal::OnB2BodyResult 0x14DAEB5: the u16 body count, 0 returns
constexpr uint16_t kOneB2Body = 1;

// CUser::OnRepeatSkillControl 0x14635A0 skips the u8 after the skill
constexpr uint8_t kUnknownRepeatSkillControlByte = 0;
// CUser::OnKishinShoukanBounds 0x14188F0 reads this u16 first and drops it
constexpr uint16_t kUnknownKishinBoundsValue = 0;
// OnB2BodyResult 0x14DAF29 reads this u8 per type 4 body and drops it
constexpr uint8_t kUnknownB2BodyResultFlag = 0;

// IsTimeLimitedItem 0x5E7FA0: dateExpire below 2079-01-01 is time limited
constexpr int64_t kPermanentFileTime = 150842304000000000;

// CUserLocal::OnTutorMsg 0x14AE418: 1 reads a hint index, 0 a text balloon
enum class TutorMsgType : uint8_t {
  kText = 0,
  kHint = 1,
};

}  // namespace

OutPacket UserChat(const UserChatMessage& message) {
  OutPacket packet(opcode::Server::kUserChat);
  packet.Encode4(message.character_id);
  packet.Encode1(message.admin ? 1 : 0);
  packet.EncodeStr(message.text);
  packet.Encode1(message.only_balloon ? 1 : 0);
  packet.Encode1(message.show_world_name ? 1 : 0);
  packet.Encode1(message.world_id);
  return packet;
}

OutPacket UserEffectRemote(const uint32_t character_id,
                           const UserEffectType type) {
  OutPacket packet(opcode::Server::kUserEffectRemote);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(type)));
  return packet;
}

OutPacket UserEffectRemoteEffectUol(const uint32_t character_id,
                                    const EffectUol& effect) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kEffectUol);
  packet.EncodeStr(effect.uol);
  packet.Encode1(effect.on_face ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(effect.duration));
  packet.Encode4(static_cast<uint32_t>(effect.option));
  return packet;
}

OutPacket UserSetOneTimeAction(const uint32_t character_id,
                               const int32_t action, const int32_t duration) {
  OutPacket packet(opcode::Server::kUserSetOneTimeAction);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(action));
  packet.Encode4(static_cast<uint32_t>(duration));
  return packet;
}

OutPacket UserEffectLocal(const UserEffectType type) {
  OutPacket packet(opcode::Server::kUserEffectLocal);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(type)));
  return packet;
}

OutPacket UserEffectLocalProtectOnDieItemUse(const ProtectOnDieItemUse& used) {
  OutPacket packet = UserEffectLocal(UserEffectType::kProtectOnDieItemUse);
  packet.Encode1(used.show_counts ? 1 : 0);
  packet.Encode1(used.times_left);
  packet.Encode1(used.days_left);
  packet.Encode4(static_cast<uint32_t>(used.item_id));
  return packet;
}

OutPacket UserEffectLocalUpgradeTombItemUse(const uint8_t left) {
  OutPacket packet = UserEffectLocal(UserEffectType::kUpgradeTombItemUse);
  packet.Encode1(left);
  return packet;
}

OutPacket UserEffectLocalPremiumUpgradeTombItemUse(const int64_t date_expire) {
  OutPacket packet =
      UserEffectLocal(UserEffectType::kPremiumUpgradeTombItemUse);
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(date_expire, kPermanentFileTime)));
  return packet;
}

OutPacket SetBuffProtector(const int32_t item_id) {
  OutPacket packet(opcode::Server::kSetBuffProtector);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket UserRespawn(const uint32_t character_id,
                      const UserRespawnResult result) {
  OutPacket packet(opcode::Server::kUserRespawn);
  packet.Encode4(character_id);
  packet.Encode4(std::to_underlying(result));
  return packet;
}

OutPacket UserEffectLocalQuest(const std::span<const QuestEffectItem> items) {
  OutPacket packet(opcode::Server::kUserEffectLocal);
  packet.Encode1(
      static_cast<uint8_t>(std::to_underlying(UserEffectType::kQuest)));
  packet.Encode1(static_cast<uint8_t>(items.size()));
  for (const QuestEffectItem& item : items) {
    packet.Encode4(static_cast<uint32_t>(item.item_id));
    packet.Encode4(static_cast<uint32_t>(item.count));
  }
  return packet;
}

OutPacket UserEffectLocalPet(const game::pet::PetEffect effect,
                             const uint8_t slot) {
  OutPacket packet = UserEffectLocal(UserEffectType::kPet);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(effect)));
  packet.Encode4(slot);
  return packet;
}

OutPacket UserEffectRemotePet(const uint32_t character_id,
                              const game::pet::PetEffect effect,
                              const uint8_t slot) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kPet);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(effect)));
  packet.Encode4(slot);
  return packet;
}

OutPacket UserEffectLocalIncDecHpRegen(const int32_t amount) {
  OutPacket packet = UserEffectLocal(UserEffectType::kIncDecHpRegenEffect);
  packet.Encode4(static_cast<uint32_t>(amount));
  return packet;
}

OutPacket UserEffectRemoteIncDecHpRegen(const uint32_t character_id,
                                        const int32_t amount) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kIncDecHpRegenEffect);
  packet.Encode4(static_cast<uint32_t>(amount));
  return packet;
}

OutPacket UserEffectRemoteSkillMoveEffect(const uint32_t character_id,
                                          const int32_t skill_id,
                                          const uint32_t moved_character_id) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillMoveEffect);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(moved_character_id);
  return packet;
}

OutPacket UserEffectLocalIncDecHpEx(const int32_t delta) {
  OutPacket packet = UserEffectLocal(UserEffectType::kIncDecHpEffectEx);
  packet.Encode4(static_cast<uint32_t>(delta));
  return packet;
}

OutPacket UserEffectRemoteIncDecHpEx(const uint32_t character_id,
                                     const int32_t delta) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kIncDecHpEffectEx);
  packet.Encode4(static_cast<uint32_t>(delta));
  return packet;
}

OutPacket UserEffectLocalSkillAffected(const int32_t skill_id,
                                       const int32_t level) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillAffected);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(level));
  return packet;
}

OutPacket UserEffectLocalPassiveToggle(const int32_t skill_id,
                                       const int32_t character_level,
                                       const int32_t skill_level,
                                       const bool show) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(show ? 1 : 0);
  return packet;
}

OutPacket UserEffectRemotePassiveToggle(const uint32_t character_id,
                                        const int32_t skill_id,
                                        const int32_t character_level,
                                        const int32_t skill_level,
                                        const bool show) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(show ? 1 : 0);
  return packet;
}

OutPacket UserEffectSkillUseBySummoned(
    const std::optional<uint32_t> remote_character_id,
    const int32_t summoned_skill_id, const int32_t skill_id,
    const uint8_t character_level, const uint8_t skill_level) {
  constexpr auto kEffect = UserEffectType::kSkillUseBySummoned;
  OutPacket packet = remote_character_id
                         ? UserEffectRemote(*remote_character_id, kEffect)
                         : UserEffectLocal(kEffect);
  packet.Encode4(static_cast<uint32_t>(summoned_skill_id));
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(character_level);
  packet.Encode1(skill_level);
  return packet;
}

OutPacket UserEffectRemoteSkillUse(const uint32_t character_id,
                                   const int32_t skill_id,
                                   const int32_t character_level,
                                   const std::optional<int32_t> skill_level,
                                   const std::span<const int32_t> tail) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  if (skill_level) {
    packet.Encode1(static_cast<uint8_t>(*skill_level));
  }
  for (const int32_t value : tail) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
  return packet;
}

OutPacket UserEffectRemoteChainsOfHell(const uint32_t character_id,
                                       const int32_t skill_id,
                                       const int32_t character_level,
                                       const int32_t skill_level,
                                       const bool facing_left,
                                       const uint32_t mob_id) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(facing_left ? 1 : 0);
  packet.Encode4(mob_id);
  return packet;
}

OutPacket UserEffectRemoteSkillSpecial(const uint32_t character_id,
                                       const int32_t skill_id,
                                       const int32_t skill_level,
                                       const std::span<const int32_t> tail) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillSpecial);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(skill_level));
  packet.Encode1(kUnusedSkillSpecialByte);
  for (const int32_t value : tail) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
  return packet;
}

OutPacket UserEffectLocalSkillPreLoopEnd(const int32_t skill_id,
                                         const int32_t duration_ms) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillPreLoopEnd);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  return packet;
}

OutPacket UserEffectRemoteSkillPreLoopEnd(const uint32_t character_id,
                                          const int32_t skill_id,
                                          const int32_t duration_ms) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillPreLoopEnd);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  return packet;
}

OutPacket UserEffectLocalSkillSpecial(const int32_t skill_id) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillSpecial);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

OutPacket UserEffectRemoteSkillSpecial(const uint32_t character_id,
                                       const int32_t skill_id) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillSpecial);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

OutPacket UserEffectRemoteSkillAffected(const uint32_t character_id,
                                        const int32_t skill_id,
                                        const int32_t level) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillAffected);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(level));
  return packet;
}

OutPacket UserEffectLocalSkillAffectedHeal(const int32_t skill_id,
                                           const int32_t level,
                                           const int32_t heal) {
  OutPacket packet = UserEffectLocalSkillAffected(skill_id, level);
  packet.Encode4(static_cast<uint32_t>(heal));
  return packet;
}

OutPacket UserEffectRemoteSkillAffectedHeal(const uint32_t character_id,
                                            const int32_t skill_id,
                                            const int32_t level,
                                            const int32_t heal) {
  OutPacket packet =
      UserEffectRemoteSkillAffected(character_id, skill_id, level);
  packet.Encode4(static_cast<uint32_t>(heal));
  return packet;
}

namespace {

void EncodeSkillAffectedSelect(OutPacket& packet,
                               const SkillAffectedSelect& effect) {
  packet.Encode4(static_cast<uint32_t>(effect.select));
  packet.Encode4(static_cast<uint32_t>(effect.suffix));
  packet.Encode4(static_cast<uint32_t>(effect.skill_id));
  packet.Encode1(static_cast<uint8_t>(effect.level));
  packet.Encode1(effect.special ? 1 : 0);
}

}  // namespace

OutPacket UserEffectLocalSkillAffectedSelect(
    const SkillAffectedSelect& effect) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillAffectedSelect);
  EncodeSkillAffectedSelect(packet, effect);
  return packet;
}

OutPacket UserEffectRemoteSkillAffectedSelect(
    const uint32_t character_id, const SkillAffectedSelect& effect) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kSkillAffectedSelect);
  EncodeSkillAffectedSelect(packet, effect);
  return packet;
}

OutPacket UserEffectLocalReserved(const bool screen_coord, const int32_t r_x,
                                  const int32_t r_y,
                                  const std::string_view scene) {
  OutPacket packet = UserEffectLocal(UserEffectType::kReservedEffect);
  packet.Encode1(screen_coord ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(r_x));
  packet.Encode4(static_cast<uint32_t>(r_y));
  packet.EncodeStr(scene);
  return packet;
}

OutPacket UserEffectLocalAvatarOriented(const std::string_view path) {
  OutPacket packet = UserEffectLocal(UserEffectType::kAvatarOriented);
  packet.EncodeStr(path);
  return packet;
}

OutPacket UserEffectRemoteAvatarOriented(const uint32_t character_id,
                                         const std::string_view path) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kAvatarOriented);
  packet.EncodeStr(path);
  return packet;
}

namespace {

void EncodeLotteryUse(OutPacket& packet, const int32_t item_id,
                      const std::string_view effect) {
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode1(effect.empty() ? 0 : 1);
  if (!effect.empty()) {
    packet.EncodeStr(effect);
  }
}

}  // namespace

OutPacket UserEffectLocalLotteryUse(const int32_t item_id,
                                    const std::string_view effect) {
  OutPacket packet = UserEffectLocal(UserEffectType::kLotteryUse);
  EncodeLotteryUse(packet, item_id, effect);
  return packet;
}

OutPacket UserEffectRemoteLotteryUse(const uint32_t character_id,
                                     const int32_t item_id,
                                     const std::string_view effect) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kLotteryUse);
  EncodeLotteryUse(packet, item_id, effect);
  return packet;
}

OutPacket UserEffectLocalLotteryUiResult(const uint8_t effect_result,
                                         const int32_t item_id,
                                         const int32_t count) {
  // CUser::OnEffect 0x14659E0 case 52 reads and drops it. v176 sends 1
  constexpr uint8_t kUnknownLotteryUiResultByte1 = 1;
  OutPacket packet = UserEffectLocal(UserEffectType::kLotteryUiResult);
  packet.Encode1(effect_result);
  packet.Encode1(kUnknownLotteryUiResultByte1);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(count));
  return packet;
}

OutPacket UserDoLotteryUI(const int16_t position, const int32_t lottery_item_id,
                          const bool irrevocable,
                          const std::span<const int32_t> shown_items) {
  OutPacket packet(opcode::Server::kUserDoLotteryUI);
  packet.Encode2(static_cast<uint16_t>(position));
  packet.Encode4(static_cast<uint32_t>(lottery_item_id));
  packet.Encode1(irrevocable ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(shown_items.size()));
  for (const int32_t item_id : shown_items) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  return packet;
}

OutPacket UserEffectLocalFadeInOut(const FadeInOut& fade) {
  OutPacket packet = UserEffectLocal(UserEffectType::kFadeInOut);
  packet.Encode4(static_cast<uint32_t>(fade.fade_in_ms));
  packet.Encode4(static_cast<uint32_t>(fade.hold_ms));
  packet.Encode4(static_cast<uint32_t>(fade.fade_out_ms));
  packet.Encode1(fade.alpha);
  return packet;
}

OutPacket VideoByScript(const std::string_view path, const bool mute_sound) {
  OutPacket packet(opcode::Server::kVideoByScript);
  packet.EncodeStr(path);
  packet.Encode1(mute_sound ? 1 : 0);
  return packet;
}

OutPacket UserChatMsg(const ChatLogType type, const std::string_view text) {
  OutPacket packet(opcode::Server::kUserChatMsg);
  packet.Encode2(static_cast<uint16_t>(std::to_underlying(type)));
  packet.EncodeStr(text);
  return packet;
}

// CUserLocal::OnSetUtilDlg 0x14AE820
OutPacket UserSetUtilDlg(const std::string_view text, const int32_t npc_id) {
  OutPacket packet(opcode::Server::kUserSetUtilDlg);
  packet.EncodeStr(text);
  packet.Encode4(static_cast<uint32_t>(npc_id));
  return packet;
}

OutPacket SkillCooltimeSet(const int32_t skill_id, const int32_t seconds) {
  OutPacket packet(opcode::Server::kSkillCooltimeSet);
  packet.Encode4(kOneSkillCooltime);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(seconds));
  return packet;
}

OutPacket ChangeLarknessStack(const game::stat::LarknessState& state) {
  OutPacket packet(opcode::Server::kChangeLarknessStack);
  state.EncodeStack(packet);
  return packet;
}

OutPacket UserSeverAckMobZoneStateChange() {
  OutPacket packet(opcode::Server::kUserSeverAckMobZoneStateChange);
  packet.Encode1(kMobZoneStateAck);
  return packet;
}

OutPacket DodgeSkillReady() {
  return OutPacket(opcode::Server::kDodgeSkillReady);
}

OutPacket SetFlipTheCoinEnabled(const bool enabled) {
  OutPacket packet(opcode::Server::kSetFlipTheCoinEnabled);
  packet.Encode1(enabled ? 1 : 0);
  return packet;
}

OutPacket UserRequestExJablin() {
  return OutPacket(opcode::Server::kUserRequestExJablin);
}

OutPacket UserFinalAttackRequest(const game::skill::FinalAttackGrant& grant) {
  OutPacket packet(opcode::Server::kUserFinalAttackRequest);
  packet.Encode4(static_cast<uint32_t>(grant.source_skill_id));
  packet.Encode4(static_cast<uint32_t>(grant.skill_id));
  packet.Encode4(static_cast<uint32_t>(grant.weapon_type));
  packet.Encode4(static_cast<uint32_t>(grant.delay));
  packet.Encode4(grant.target);
  if (game::skill::HasFinalAttackGrantPoint(grant.skill_id)) {
    packet.Encode1(grant.point.left ? 1 : 0);
    packet.Encode2(static_cast<uint16_t>(grant.point.x));
    packet.Encode2(static_cast<uint16_t>(grant.point.y));
  }
  return packet;
}

OutPacket UserOpenUI(const uint16_t ui_type) {
  OutPacket packet(opcode::Server::kUserOpenUI);
  packet.Encode2(ui_type);
  return packet;
}

OutPacket UserBalloonMsg(const BalloonMessage& balloon) {
  constexpr uint8_t kOnBalloonMsg14C3F50OverAvatar = 1;
  constexpr uint8_t kOnBalloonMsg14C3F50AtPoint = 0;
  OutPacket packet(opcode::Server::kUserBalloonMsg);
  packet.EncodeStr(balloon.text);
  packet.Encode2(balloon.width);
  packet.Encode2(balloon.seconds);
  if (!balloon.position) {
    packet.Encode1(kOnBalloonMsg14C3F50OverAvatar);
    return packet;
  }
  packet.Encode1(kOnBalloonMsg14C3F50AtPoint);
  packet.Encode4(static_cast<uint32_t>(balloon.position->first));
  packet.Encode4(static_cast<uint32_t>(balloon.position->second));
  return packet;
}

OutPacket UserEmotionLocal(const int32_t emotion, const int32_t duration_ms) {
  constexpr uint8_t kOnEmotion1419950ForcedHoldsFace = 1;
  OutPacket packet(opcode::Server::kUserEmotionLocal);
  packet.Encode4(static_cast<uint32_t>(emotion));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  packet.Encode1(kOnEmotion1419950ForcedHoldsFace);
  return packet;
}

OutPacket UserOpenUIWithOption(const int32_t ui_type, const int32_t option,
                               const std::span<const int32_t> values) {
  OutPacket packet(opcode::Server::kUserOpenUIWithOption);
  packet.Encode4(static_cast<uint32_t>(ui_type));
  packet.Encode4(static_cast<uint32_t>(option));
  packet.Encode4(static_cast<uint32_t>(values.size()));
  for (const int32_t value : values) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
  return packet;
}

OutPacket BagItemUseResult(const uint8_t bag_index, const int32_t bag_item_id,
                           const bool new_bag) {
  // OnBagItemUseResult 0x14B9FD0 ORs it with the new bag byte, both unnamed
  constexpr uint8_t kUnknownBagItemUseResultByte = 0;
  OutPacket packet(opcode::Server::kUserBagItemUseResult);
  packet.Encode4(bag_index);
  packet.Encode4(static_cast<uint32_t>(bag_item_id));
  packet.Encode1(new_bag ? 1 : 0);
  packet.Encode1(kUnknownBagItemUseResultByte);
  return packet;
}

OutPacket UserCloseUI(const uint8_t ui_type) {
  OutPacket packet(opcode::Server::kUserCloseUI);
  packet.Encode1(ui_type);
  return packet;
}

OutPacket ModComboResponse(const int32_t combo) {
  OutPacket packet(opcode::Server::kModCombo);
  packet.Encode4(static_cast<uint32_t>(combo));
  return packet;
}

namespace {

// CUserLocal::OnDKTransformSkillSlotResult 0x14892F0: 0 changes nothing
constexpr uint8_t kSkillSlotResultOk = 1;
constexpr uint8_t kSkillSlotResultRefused = 0;
// 0x14892F0 reads a second u8 slot and u32 skill when this u8 is nonzero
constexpr uint8_t kOneSkillSlot = 0;
constexpr uint8_t kTwoSkillSlots = 1;

}  // namespace

OutPacket DKTransformSkillSlotResult(const uint8_t slot,
                                     const int32_t skill_id) {
  OutPacket packet(opcode::Server::kDKTransformSkillSlotResult);
  packet.Encode1(kSkillSlotResultOk);
  packet.Encode1(slot);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(kOneSkillSlot);
  return packet;
}

OutPacket DKTransformSkillSlotResult(const uint8_t slot, const int32_t skill_id,
                                     const uint8_t second_slot,
                                     const int32_t second_skill_id) {
  OutPacket packet(opcode::Server::kDKTransformSkillSlotResult);
  packet.Encode1(kSkillSlotResultOk);
  packet.Encode1(slot);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(kTwoSkillSlots);
  packet.Encode1(second_slot);
  packet.Encode4(static_cast<uint32_t>(second_skill_id));
  return packet;
}

OutPacket DKTransformSkillSlotRefused() {
  OutPacket packet(opcode::Server::kDKTransformSkillSlotResult);
  packet.Encode1(kSkillSlotResultRefused);
  return packet;
}

OutPacket IncJudgementStackResponse(const uint8_t count) {
  OutPacket packet(opcode::Server::kIncJudgementStackResponse);
  packet.Encode1(count);
  return packet;
}

OutPacket JaguarSkill(const int32_t skill_id) {
  OutPacket packet(opcode::Server::kJaguarSkill);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

namespace {

void EncodeSkillUseHead(OutPacket& packet, const int32_t skill_id,
                        const int32_t character_level,
                        const int32_t skill_level) {
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(static_cast<uint8_t>(character_level));
  packet.Encode1(static_cast<uint8_t>(skill_level));
}

void EncodeCalledMobSpot(OutPacket& packet, const bool left, const int16_t x,
                         const int16_t y) {
  packet.Encode1(left ? 1 : 0);
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
}

}  // namespace

OutPacket UserEffectLocalCaptureResult(const int32_t skill_id,
                                       const int32_t character_level,
                                       const int32_t skill_level,
                                       const uint8_t result) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillUse);
  EncodeSkillUseHead(packet, skill_id, character_level, skill_level);
  packet.Encode1(result);
  return packet;
}

OutPacket UserEffectRemoteCaptureResult(const uint32_t character_id,
                                        const int32_t skill_id,
                                        const int32_t character_level,
                                        const int32_t skill_level,
                                        const uint8_t result) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  EncodeSkillUseHead(packet, skill_id, character_level, skill_level);
  packet.Encode1(result);
  return packet;
}

OutPacket UserEffectLocalCallOfTheHunter(const int32_t skill_id,
                                         const int32_t character_level,
                                         const int32_t skill_level,
                                         const bool left, const int16_t x,
                                         const int16_t y) {
  OutPacket packet = UserEffectLocal(UserEffectType::kSkillUse);
  EncodeSkillUseHead(packet, skill_id, character_level, skill_level);
  EncodeCalledMobSpot(packet, left, x, y);
  return packet;
}

OutPacket UserEffectRemoteCallOfTheHunter(const uint32_t character_id,
                                          const int32_t skill_id,
                                          const int32_t character_level,
                                          const int32_t skill_level,
                                          const bool left, const int16_t x,
                                          const int16_t y) {
  OutPacket packet = UserEffectRemote(character_id, UserEffectType::kSkillUse);
  EncodeSkillUseHead(packet, skill_id, character_level, skill_level);
  EncodeCalledMobSpot(packet, left, x, y);
  return packet;
}

namespace {

void EncodeFoxManActionSetUsed(OutPacket& packet,
                               const FoxManActionSetUsed& used,
                               const uint8_t force) {
  packet.Encode2(used.fox_man_type);
  packet.Encode4(used.action_set);
  packet.Encode1(used.upgraded ? 1 : 0);
  packet.Encode1(used.skill_level);
  packet.Encode1(force);
}

}  // namespace

OutPacket UserEffectLocalFoxManActionSetUsed(const FoxManActionSetUsed& used,
                                             const bool force) {
  OutPacket packet = UserEffectLocal(UserEffectType::kActionSetUsed);
  EncodeFoxManActionSetUsed(packet, used, force ? 1 : 0);
  return packet;
}

OutPacket UserEffectRemoteFoxManActionSetUsed(const uint32_t character_id,
                                              const FoxManActionSetUsed& used) {
  OutPacket packet =
      UserEffectRemote(character_id, UserEffectType::kActionSetUsed);
  EncodeFoxManActionSetUsed(packet, used,
                            game::constants::kFoxManActionSetNotForced);
  return packet;
}

OutPacket IncComboResponseByComboRecharge(const int32_t combo) {
  OutPacket packet(opcode::Server::kIncComboByComboRecharge);
  packet.Encode4(static_cast<uint32_t>(combo));
  return packet;
}

OutPacket UserHireTutor(const bool hire) {
  OutPacket packet(opcode::Server::kUserHireTutor);
  packet.Encode1(hire ? 1 : 0);
  return packet;
}

OutPacket UserTutorHint(const int32_t hint, const int32_t duration_ms) {
  OutPacket packet(opcode::Server::kUserTutorMsg);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(TutorMsgType::kHint)));
  packet.Encode4(static_cast<uint32_t>(hint));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  return packet;
}

OutPacket UserTutorSay(const std::string_view text, const int32_t width,
                       const int32_t duration_ms) {
  OutPacket packet(opcode::Server::kUserTutorMsg);
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(TutorMsgType::kText)));
  packet.EncodeStr(text);
  packet.Encode4(static_cast<uint32_t>(width));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  return packet;
}

OutPacket UserBonusAttackRequest(const int32_t skill_id,
                                 const int32_t attack_count,
                                 const std::span<const uint32_t> mob_ids,
                                 const std::chrono::milliseconds mob_delay) {
  OutPacket packet(opcode::Server::kUserBonusAttackRequest);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(mob_ids.size()));
  packet.Encode4(static_cast<uint32_t>(attack_count));
  for (size_t index = 0; index < mob_ids.size(); ++index) {
    packet.Encode4(mob_ids[index]);
    packet.Encode4(static_cast<uint32_t>(mob_delay.count()) *
                   static_cast<uint32_t>(index));
  }
  return packet;
}

OutPacket UserExplosionAttack(const int32_t skill_id, const int32_t x,
                              const int32_t y, const uint32_t mob_id,
                              const uint32_t key) {
  OutPacket packet(opcode::Server::kUserExplosionAttack);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  packet.Encode4(mob_id);
  packet.Encode4(key);
  return packet;
}

OutPacket FlameWizardElementFlameSummon() {
  return OutPacket(opcode::Server::kFlameWizardElementFlameSummon);
}

OutPacket UserTeleportByCalling(const bool excl_request_reset,
                                const TeleportCallingType type,
                                const uint32_t caller_id, const int16_t x,
                                const int16_t y) {
  OutPacket packet(opcode::Server::kUserTeleport);
  packet.Encode1(excl_request_reset ? 1 : 0);
  packet.Encode1(std::to_underlying(type));
  packet.Encode4(caller_id);
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  return packet;
}

OutPacket UserBuffzoneEffect(const int32_t item_id) {
  OutPacket packet(opcode::Server::kUserBuffzoneEffect);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket UserB2BodyCreateResult(const uint32_t owner_id,
                                 const int32_t field_id, const uint8_t flag,
                                 const game::field::B2BodyCreateRequest& body) {
  OutPacket packet(opcode::Server::kUserB2BodyResult);
  packet.Encode2(std::to_underlying(game::field::B2BodyType::kCreate));
  packet.Encode4(owner_id);
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode2(kOneB2Body);
  packet.Encode4(body.body_serial);
  packet.Encode1(std::to_underlying(body.shape));
  packet.Encode1(flag);
  packet.Encode2(static_cast<uint16_t>(body.x));
  packet.Encode2(static_cast<uint16_t>(body.y));
  if (body.shape == game::field::B2BodyShape::kBox) {
    packet.Encode2(body.width);
    packet.Encode2(body.height);
  }
  packet.Encode2(body.life);
  packet.Encode2(body.density);
  packet.Encode2(body.friction);
  packet.Encode2(body.restitution);
  packet.Encode4(static_cast<uint32_t>(body.skill_id));
  packet.Encode2(body.skill_level);
  packet.Encode1(body.left ? 1 : 0);
  return packet;
}

OutPacket UserB2BodySetVelocityResult(const uint32_t owner_id,
                                      const int32_t field_id,
                                      const uint32_t body_owner_id,
                                      const int32_t skill_id, const int32_t vx,
                                      const int32_t vy) {
  OutPacket packet(opcode::Server::kUserB2BodyResult);
  packet.Encode2(std::to_underlying(game::field::B2BodyType::kSetVelocity));
  packet.Encode4(owner_id);
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode4(body_owner_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(vx));
  packet.Encode4(static_cast<uint32_t>(vy));
  return packet;
}

OutPacket UserB2BodyResult(const uint32_t owner_id, const int32_t field_id,
                           const game::field::B2BodyRequest& body,
                           const int32_t life_ms) {
  OutPacket packet(opcode::Server::kUserB2BodyResult);
  packet.Encode2(static_cast<uint16_t>(std::to_underlying(body.type)));
  packet.Encode4(owner_id);
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode2(kOneB2Body);
  packet.Encode1(kUnknownB2BodyResultFlag);
  packet.Encode2(static_cast<uint16_t>(body.x));
  packet.Encode2(static_cast<uint16_t>(body.y));
  packet.Encode4(static_cast<uint32_t>(life_ms));
  packet.Encode2(body.density);
  packet.Encode2(body.friction);
  packet.Encode2(body.restitution);
  packet.Encode4(static_cast<uint32_t>(body.skill_id));
  packet.Encode1(body.left ? 1 : 0);
  // 0x14DB872 sets vx as sent, where the owner's 0x8788DD signs it by facing
  packet.Encode4(static_cast<uint32_t>(body.left ? -body.vx : body.vx));
  packet.Encode4(static_cast<uint32_t>(body.vy));
  return packet;
}

OutPacket RepeatSkillControl(const uint32_t character_id,
                             const int32_t skill_id, const uint8_t level,
                             const uint8_t state) {
  OutPacket packet(opcode::Server::kUserRepeatSkillControl);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(kUnknownRepeatSkillControlByte);
  packet.Encode1(level);
  packet.Encode1(state);
  return packet;
}

OutPacket UserTeslaTriangle(const uint32_t owner_id,
                            const std::span<const uint32_t> coil_ids) {
  OutPacket packet(opcode::Server::kUserTeslaTriangle);
  packet.Encode4(owner_id);
  for (const uint32_t coil_id : coil_ids) {
    packet.Encode4(coil_id);
  }
  return packet;
}

OutPacket KishinShoukanBounds(const uint32_t owner_id,
                              const uint32_t summoned_a,
                              const uint32_t summoned_b,
                              const game::summoned::SummonedBounds& bounds) {
  OutPacket packet(opcode::Server::kUserKishinShoukanBounds);
  packet.Encode4(owner_id);
  packet.Encode2(kUnknownKishinBoundsValue);
  packet.Encode4(summoned_a);
  packet.Encode4(summoned_b);
  bounds.Encode(packet);
  return packet;
}

OutPacket UserSoulBombAttack(
    const std::chrono::milliseconds delay,
    const std::span<const game::combat::AttackPoint> points) {
  OutPacket packet(opcode::Server::kUserSoulBombAttack);
  packet.Encode2(static_cast<uint16_t>(delay.count()));
  packet.Encode1(static_cast<uint8_t>(points.size()));
  for (const game::combat::AttackPoint& point : points) {
    packet.Encode2(static_cast<uint16_t>(point.x));
    packet.Encode2(static_cast<uint16_t>(point.y));
  }
  return packet;
}

OutPacket RuneStoneUseAck(const game::rune_stone::RuneResultType result,
                          const std::chrono::milliseconds remain) {
  OutPacket packet(opcode::Server::kRuneStoneUseAck);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  if (result == game::rune_stone::RuneResultType::kWaitToUseRune) {
    packet.Encode4(static_cast<uint32_t>(remain.count()));
  }
  return packet;
}

OutPacket RuneStoneSkillAck(const game::rune_stone::RuneStoneType type) {
  OutPacket packet(opcode::Server::kRuneStoneSkillAck);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  return packet;
}

OutPacket ResetRuneStoneAction() {
  return OutPacket(opcode::Server::kResetRuneStoneAction);
}

OutPacket MoveParticleEff(const MoveParticle& particle) {
  OutPacket packet(opcode::Server::kMoveParticleEff);
  packet.EncodeStr(particle.type);
  packet.Encode2(static_cast<uint16_t>(particle.start_x));
  packet.Encode2(static_cast<uint16_t>(particle.start_y));
  packet.Encode2(static_cast<uint16_t>(particle.end_x));
  packet.Encode2(static_cast<uint16_t>(particle.end_y));
  packet.Encode2(particle.move_ms);
  packet.Encode2(particle.total_count);
  packet.Encode2(particle.spray_min);
  packet.Encode2(particle.spray_max);
  return packet;
}

OutPacket UserExplode(const uint32_t character_id, const int32_t reason,
                      const int16_t x, const int16_t y,
                      const std::span<const ExplodeVictim> victims) {
  const size_t count =
      std::min<size_t>(victims.size(), std::numeric_limits<uint8_t>::max());
  OutPacket packet(opcode::Server::kUserExplode);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(reason));
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  packet.Encode1(static_cast<uint8_t>(count));
  for (const ExplodeVictim& victim : victims.first(count)) {
    packet.Encode4(victim.character_id);
    packet.Encode4(static_cast<uint32_t>(victim.damage));
  }
  return packet;
}

OutPacket SetDead(const uint8_t effect) {
  OutPacket packet(opcode::Server::kSetDead);
  packet.Encode1(effect);
  return packet;
}

}  // namespace lonems::net::packets::user
