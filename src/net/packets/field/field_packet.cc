#include "net/packets/field/field_packet.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/combat.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "game/field/quick_move/quick_move.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

constexpr uint8_t kObtacleAtomPresent = 1;
constexpr uint8_t kObtacleNoCreateEffect = 0;
constexpr uint8_t kObtacleHasCreateEffect = 1;
constexpr uint8_t kDebuffObjMore = 1;
constexpr uint8_t kDebuffObjListEnd = 0;
constexpr uint32_t kDebuffObjOffIterations = 1;
constexpr uint32_t kDebuffObjOffIgnoredKey = 0;
constexpr uint32_t kDebuffObjOffIgnoredDataType = 0;

void ObtacleAtomInfo::Encode(OutPacket& packet) const {
  packet.Encode1(kObtacleAtomPresent);
  packet.Encode4(type);
  packet.Encode4(key);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  packet.Encode4(static_cast<uint32_t>(speed));
  packet.Encode4(static_cast<uint32_t>(speed_factor));
  packet.Encode4(unused);
  packet.Encode4(radius);
  packet.Encode4(damage_r);
  packet.Encode4(delay_ms);
  packet.Encode4(distance);
  packet.Encode4(angle);
}

OutPacket ObtacleAtomCreate(
    const std::span<const ObtacleAtomInfo> atoms,
    const std::optional<ObtacleAtomCreateEffect>& effect) {
  OutPacket packet(opcode::Server::kObtacleAtomCreate);
  packet.Encode4(static_cast<uint32_t>(atoms.size()));
  if (effect) {
    packet.Encode1(kObtacleHasCreateEffect);
    packet.Encode4(effect->effect_id);
    packet.Encode1(effect->flip ? 1 : 0);
    packet.Encode4(effect->duration_ms);
    packet.Encode4(static_cast<uint32_t>(effect->y));
    packet.Encode4(static_cast<uint32_t>(effect->x1));
    packet.Encode4(static_cast<uint32_t>(effect->x2));
  } else {
    packet.Encode1(kObtacleNoCreateEffect);
  }
  for (const ObtacleAtomInfo& atom : atoms) {
    atom.Encode(packet);
  }
  return packet;
}

OutPacket ObtacleAtomClear() {
  return OutPacket(opcode::Server::kObtacleAtomClear);
}

namespace {

OutPacket EncodeDebuffObjList(const opcode::Server opcode,
                              const std::span<const DebuffObjEntry> entries) {
  OutPacket packet(opcode);
  for (const DebuffObjEntry& entry : entries) {
    packet.Encode1(kDebuffObjMore);
    packet.Encode4(entry.key);
    packet.Encode4(entry.data_type);
    packet.EncodeStr(entry.tag);
    packet.EncodeStr(entry.effect);
    packet.Encode1(std::to_underlying(entry.kind));
  }
  packet.Encode1(kDebuffObjListEnd);
  return packet;
}

}  // namespace

OutPacket DebuffObjOn(const std::span<const DebuffObjEntry> entries) {
  return EncodeDebuffObjList(opcode::Server::kDebuffObjOn, entries);
}

OutPacket DebuffObjOnIfAbsent(const std::span<const DebuffObjEntry> entries) {
  return EncodeDebuffObjList(opcode::Server::kDebuffObjOnIfAbsent, entries);
}

OutPacket DebuffObjOff() {
  OutPacket packet(opcode::Server::kDebuffObjOff);
  packet.Encode4(kDebuffObjOffIterations);
  packet.Encode4(kDebuffObjOffIgnoredKey);
  packet.Encode4(kDebuffObjOffIgnoredDataType);
  return packet;
}

OutPacket FieldCreateFallingCatcher(
    const std::string_view effect, const uint32_t key,
    const std::span<const game::field::FallingCatcherPoint> points) {
  OutPacket packet(opcode::Server::kFieldCreateFallingCatcher);
  packet.EncodeStr(effect);
  packet.Encode4(key);
  packet.Encode4(static_cast<uint32_t>(points.size()));
  for (const game::field::FallingCatcherPoint& point : points) {
    packet.Encode4(static_cast<uint32_t>(point.x));
    packet.Encode4(static_cast<uint32_t>(point.y));
  }
  return packet;
}

OutPacket EliteState(const game::mob::EliteStage stage, const bool skip_popup,
                     const std::string_view bgm, const std::string_view back) {
  OutPacket packet(opcode::Server::kEliteState);
  packet.Encode4(std::to_underlying(stage));
  packet.Encode4(skip_popup ? 1 : 0);
  if (stage == game::mob::EliteStage::kSpecialEliteSummon) {
    packet.EncodeStr(bgm);
  } else if (stage == game::mob::EliteStage::kBonus) {
    packet.EncodeStr(bgm);
    packet.EncodeStr(back);
  }
  return packet;
}

OutPacket FieldValue(const std::string_view key, const std::string_view value) {
  OutPacket packet(opcode::Server::kFieldValue);
  packet.EncodeStr(key);
  packet.EncodeStr(value);
  return packet;
}

OutPacket DeathCountInfo(const int32_t lives_left) {
  OutPacket packet(opcode::Server::kDeathCountInfo);
  packet.Encode4(static_cast<uint32_t>(lives_left));
  return packet;
}

OutPacket ChangeMobZone(const uint32_t mob_id, const int32_t zone) {
  OutPacket packet(opcode::Server::kChangeMobZone);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(zone));
  return packet;
}

OutPacket SetQuickMoveInfo(const game::field::QuickMoveList& list) {
  OutPacket packet(opcode::Server::kSetQuickMoveInfo);
  packet.Encode1(static_cast<uint8_t>(list.entries().size()));
  for (const game::field::QuickMoveInfo* info : list.entries()) {
    info->Encode(packet);
  }
  return packet;
}

OutPacket TransferFieldReqIgnored(const TransferFieldReqIgnoredCode code) {
  OutPacket packet(opcode::Server::kTransferFieldReqIgnored);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket TransferChannelReqIgnored(const TransferChannelReqIgnoredCode code) {
  OutPacket packet(opcode::Server::kTransferChannelReqIgnored);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket Clock(const int32_t seconds) {
  OutPacket packet(opcode::Server::kClock);
  packet.Encode1(std::to_underlying(ClockType::kCountdown));
  packet.Encode4(static_cast<uint32_t>(seconds));
  return packet;
}

OutPacket DestroyClock() { return OutPacket(opcode::Server::kDestroyClock); }

OutPacket ClockWithArrow(const bool slow, const int32_t seconds) {
  OutPacket packet(opcode::Server::kClock);
  packet.Encode1(std::to_underlying(ClockType::kArrowCountdown));
  packet.Encode1(slow ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(seconds));
  return packet;
}

OutPacket TimerGauge(const int32_t total_ms, const int32_t remaining_ms) {
  OutPacket packet(opcode::Server::kClock);
  packet.Encode1(std::to_underlying(ClockType::kTimerGauge));
  packet.Encode4(static_cast<uint32_t>(total_ms));
  packet.Encode4(static_cast<uint32_t>(remaining_ms));
  return packet;
}

OutPacket DestroyTimerGauge() {
  constexpr int32_t kTimerGaugeCloseTotal = -1;
  constexpr int32_t kTimerGaugeClosedRemainingMs = 0;
  return TimerGauge(kTimerGaugeCloseTotal, kTimerGaugeClosedRemainingMs);
}

OutPacket GiantBossClock(const int32_t total_ms, const int32_t remaining_ms) {
  OutPacket packet(opcode::Server::kClock);
  packet.Encode1(std::to_underlying(ClockType::kGiantBoss));
  packet.Encode4(static_cast<uint32_t>(total_ms));
  packet.Encode4(static_cast<uint32_t>(remaining_ms));
  return packet;
}

OutPacket DestroyGiantBossClock() {
  // CField::OnClock 0x797360 -> GiantBoss gauge close sentinel
  constexpr int32_t kCloseGauge = -1;
  // CField::OnClock 0x797360 -> remaining time for the closed gauge
  constexpr int32_t kClosedRemainingMs = 0;
  return GiantBossClock(kCloseGauge, kClosedRemainingMs);
}

OutPacket GiantBossSetFieldVariables(
    const std::span<const GiantBossFieldVariable> variables) {
  OutPacket packet(opcode::Server::kGiantBossSetFieldVariables);
  packet.Encode4(static_cast<uint32_t>(variables.size()));
  for (const auto& [room, progress] : variables) {
    packet.EncodeStr(room);
    packet.EncodeStr(progress);
  }
  return packet;
}

OutPacket GiantBossPortalOpen(const std::string_view name,
                              const int32_t state) {
  OutPacket packet(opcode::Server::kGiantBossPortalOpen);
  packet.EncodeStr(name);
  packet.Encode4(static_cast<uint32_t>(state));
  return packet;
}

OutPacket B2FootHoldCreate(const int32_t field_id,
                           const std::span<const B2FootHoldBody> bodies) {
  // CField::OnB2FootHoldCreate 0x7B3F70 returns on any other mode
  constexpr uint16_t kB2FootHoldCreateMode = 0;
  OutPacket packet(opcode::Server::kB2FootHoldCreate);
  packet.Encode2(kB2FootHoldCreateMode);
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode2(static_cast<uint16_t>(bodies.size()));
  for (const B2FootHoldBody& body : bodies) {
    packet.Encode1(std::to_underlying(body.body_type));
    packet.Encode2(static_cast<uint16_t>(body.x));
    packet.Encode2(static_cast<uint16_t>(body.y));
    packet.Encode2(static_cast<uint16_t>(body.life_seconds));
    packet.Encode2(body.density);
    packet.Encode2(body.friction);
    packet.Encode2(body.restitution);
    packet.Encode2(body.velocity_y);
  }
  return packet;
}

OutPacket FootHoldInfo(const std::span<const FootHoldGroup> groups) {
  OutPacket packet(opcode::Server::kFootHoldInfo);
  packet.Encode4(static_cast<uint32_t>(groups.size()));
  for (const FootHoldGroup& group : groups) {
    packet.EncodeStr(group.name);
    packet.Encode4(group.active ? 1 : 0);
    packet.Encode4(static_cast<uint32_t>(group.serial_numbers.size()));
    for (const int32_t sn : group.serial_numbers) {
      packet.Encode4(static_cast<uint32_t>(sn));
    }
  }
  return packet;
}

OutPacket ZakumTimer(const ClosingNoticeKind kind, const int32_t minutes) {
  OutPacket packet(opcode::Server::kZakumTimer);
  packet.Encode1(std::to_underlying(kind));
  packet.Encode4(static_cast<uint32_t>(minutes));
  return packet;
}

OutPacket HorntailCaveClosureNotice(const ClosingNoticeKind kind,
                                    const int32_t minutes) {
  OutPacket packet(opcode::Server::kHorntailCaveClosureNotice);
  packet.Encode1(std::to_underlying(kind));
  packet.Encode4(static_cast<uint32_t>(minutes));
  return packet;
}

namespace {

OutPacket FieldEffect(const FieldEffectType type) {
  OutPacket packet(opcode::Server::kFieldEffect);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket FieldEffectTremble(const bool heavy, const int32_t delay_ms,
                             const uint16_t force) {
  OutPacket packet = FieldEffect(FieldEffectType::kTremble);
  packet.Encode1(heavy ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(delay_ms));
  packet.Encode2(force);
  return packet;
}

OutPacket FieldEffectScreen(const std::string_view path) {
  OutPacket packet = FieldEffect(FieldEffectType::kScreen);
  packet.EncodeStr(path);
  return packet;
}

OutPacket FieldEffectScreenAutoLetterBox(const std::string_view path,
                                         const int32_t z_offset) {
  OutPacket packet = FieldEffect(FieldEffectType::kScreenAutoLetterBox);
  packet.EncodeStr(path);
  packet.Encode4(static_cast<uint32_t>(z_offset));
  return packet;
}

OutPacket FieldEffectSound(const std::string_view path) {
  OutPacket packet = FieldEffect(FieldEffectType::kSound);
  packet.EncodeStr(path);
  return packet;
}

OutPacket FieldEffectObject(const std::string_view name) {
  OutPacket packet = FieldEffect(FieldEffectType::kObject);
  packet.EncodeStr(name);
  return packet;
}

OutPacket FieldEffectTopScreen(const std::string_view path) {
  OutPacket packet = FieldEffect(FieldEffectType::kTopScreen);
  packet.EncodeStr(path);
  return packet;
}

OutPacket FieldEffectStageClear(const int32_t exp) {
  OutPacket packet = FieldEffect(FieldEffectType::kStageClear);
  packet.Encode4(static_cast<uint32_t>(exp));
  return packet;
}

OutPacket FieldKillCount(const int32_t count) {
  OutPacket packet(opcode::Server::kFieldKillCount);
  packet.Encode4(static_cast<uint32_t>(count));
  return packet;
}

OutPacket SetObjectState(const std::string_view name, const int32_t state) {
  OutPacket packet(opcode::Server::kSetObjectState);
  packet.EncodeStr(name);
  packet.Encode4(static_cast<uint32_t>(state));
  return packet;
}

OutPacket SetChangingObjectStates(
    const std::span<const ChangingObjectState> states) {
  OutPacket packet(opcode::Server::kSetChangingObjectStates);
  packet.Encode4(static_cast<uint32_t>(states.size()));
  for (const ChangingObjectState& state : states) {
    packet.EncodeStr(state.name);
    packet.Encode4(static_cast<uint32_t>(state.state));
  }
  return packet;
}

OutPacket ResetChangingObjectStates() {
  return OutPacket(opcode::Server::kResetChangingObjectStates);
}

OutPacket FieldEffectChangeBgm(const std::string_view path,
                               const int32_t start_ms) {
  OutPacket packet = FieldEffect(FieldEffectType::kChangeBgm);
  packet.EncodeStr(path);
  packet.Encode4(static_cast<uint32_t>(start_ms));
  return packet;
}

OutPacket FieldEffectBlind(const FieldBlind& blind) {
  OutPacket packet = FieldEffect(FieldEffectType::kBlind);
  packet.Encode1(blind.on ? 1 : 0);
  packet.Encode2(blind.alpha);
  packet.Encode2(blind.red);
  packet.Encode2(blind.green);
  packet.Encode2(blind.blue);
  packet.Encode4(static_cast<uint32_t>(blind.ms));
  return packet;
}

OutPacket FieldEffectMobHpTag(const MobHpTag& tag) {
  OutPacket packet = FieldEffect(FieldEffectType::kMobHpTag);
  packet.Encode4(static_cast<uint32_t>(tag.template_id));
  packet.Encode4(static_cast<uint32_t>(tag.hp));
  packet.Encode4(static_cast<uint32_t>(tag.max_hp));
  packet.Encode1(tag.tag_color);
  packet.Encode1(tag.tag_bgcolor);
  return packet;
}

OutPacket ChatLetClientConnect(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kChatLetClientConnect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket GroupMessage(const GroupMessageType type, const std::string_view name,
                       const std::string_view text) {
  OutPacket packet(opcode::Server::kGroupMessage);
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(name);
  packet.EncodeStr(text);
  return packet;
}

OutPacket WhisperFindInField(const WhisperType type,
                             const std::string_view name,
                             const uint32_t field_id, const int32_t x,
                             const int32_t y) {
  OutPacket packet(opcode::Server::kWhisper);
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(name);
  packet.Encode1(std::to_underlying(WhisperFindResult::kField));
  packet.Encode4(field_id);
  if (type == WhisperType::kFindResult) {
    packet.Encode4(static_cast<uint32_t>(x));
    packet.Encode4(static_cast<uint32_t>(y));
  }
  return packet;
}

OutPacket WhisperFound(const WhisperType type, const std::string_view name,
                       const WhisperFindResult result, const uint32_t value) {
  OutPacket packet(opcode::Server::kWhisper);
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(name);
  packet.Encode1(std::to_underlying(result));
  packet.Encode4(value);
  return packet;
}

OutPacket WhisperResult(const WhisperType type, const std::string_view target,
                        const bool delivered) {
  OutPacket packet(opcode::Server::kWhisper);
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(target);
  packet.Encode1(delivered ? 1 : 0);
  return packet;
}

OutPacket WhisperMessage(const std::string_view sender,
                         const uint8_t channel_id, const bool is_admin,
                         const std::string_view text) {
  OutPacket packet(opcode::Server::kWhisper);
  packet.Encode1(std::to_underlying(WhisperType::kWhisper));
  packet.EncodeStr(sender);
  packet.Encode1(channel_id);
  packet.Encode1(is_admin ? 1 : 0);
  packet.EncodeStr(text);
  return packet;
}

OutPacket WhisperBlocked(const std::string_view name) {
  // CField::OnWhisper 0x7B3855: nonzero prints 170, zero prints 177
  constexpr uint8_t kWhispersDisabled = 0;
  OutPacket packet(opcode::Server::kWhisper);
  packet.Encode1(std::to_underlying(WhisperType::kBlocked));
  packet.EncodeStr(name);
  packet.Encode1(kWhispersDisabled);
  return packet;
}

OutPacket CreateForceAtom(const uint32_t character_id,
                          const game::combat::ForceAtomType type,
                          const uint32_t target_mob_id, const int32_t skill_id,
                          const game::combat::ForceAtomInfo& atom) {
  // 0x7B456F: nonzero adds the u32 of the mob that fires the atoms
  constexpr uint8_t kNotFromMob = 0;
  // 0x7B45F3 -> CField::CreateForceAtom a7: the atoms fly at mobs
  constexpr uint8_t kToMob = 1;
  // 0x7B46CE: each atom follows a nonzero u8, a zero one ends the list
  constexpr uint8_t kMoreAtoms = 1;
  constexpr uint8_t kAtomsEnd = 0;
  // 0x7B4606: these types read a u32 target count before the targets
  constexpr std::array<int32_t, 10> kTargetListTypes = {2,  3,  6,  7,  11,
                                                        12, 13, 17, 19, 20};
  constexpr uint32_t kOneTarget = 1;
  OutPacket packet(opcode::Server::kCreateForceAtom);
  packet.Encode1(kNotFromMob);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  packet.Encode1(kToMob);
  if (std::ranges::contains(kTargetListTypes, std::to_underlying(type))) {
    packet.Encode4(kOneTarget);
  }
  packet.Encode4(target_mob_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(kMoreAtoms);
  atom.Encode(packet);
  packet.Encode1(kAtomsEnd);
  return packet;
}

OutPacket CreateNonTargetForceAtom(const uint32_t character_id,
                                   const int32_t skill_id,
                                   const game::combat::ForceAtomInfo& atom,
                                   const int32_t arrive_direction,
                                   const int32_t arrive_distance) {
  // 0x7B456F: nonzero adds the u32 of the mob that fires the atoms
  constexpr uint8_t kNotFromMob = 0;
  // 0x7B45F3 -> CField::CreateForceAtom a7, which the type ignores
  constexpr uint8_t kToMob = 1;
  // 0x7B4606: type 17 reads a target count, CForceAtom_NonTargetAttack none
  constexpr uint32_t kNoTargets = 0;
  // 0x7B46CE: each atom follows a nonzero u8, a zero one ends the list
  constexpr uint8_t kMoreAtoms = 1;
  constexpr uint8_t kAtomsEnd = 0;
  OutPacket packet(opcode::Server::kCreateForceAtom);
  packet.Encode1(kNotFromMob);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(
      std::to_underlying(game::combat::ForceAtomType::kFlameOrb)));
  packet.Encode1(kToMob);
  packet.Encode4(kNoTargets);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(kMoreAtoms);
  atom.Encode(packet);
  packet.Encode1(kAtomsEnd);
  packet.Encode4(static_cast<uint32_t>(arrive_direction));
  packet.Encode4(static_cast<uint32_t>(arrive_distance));
  return packet;
}

OutPacket CreateMobStartLocalForceAtom(
    const uint32_t character_id, const uint32_t mob_id,
    const game::combat::ForceAtomType type,
    const std::span<const game::combat::ForceAtomInfo> atoms) {
  // 0x7B456F: nonzero reads the owner id before the mob id
  constexpr uint8_t kFromMob = 1;
  // 0x7B46CE: each atom follows a nonzero u8, a zero one ends the list
  constexpr uint8_t kMoreAtoms = 1;
  constexpr uint8_t kAtomsEnd = 0;
  OutPacket packet(opcode::Server::kCreateForceAtom);
  packet.Encode1(kFromMob);
  packet.Encode4(character_id);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  for (const game::combat::ForceAtomInfo& atom : atoms) {
    packet.Encode1(kMoreAtoms);
    atom.Encode(packet);
  }
  packet.Encode1(kAtomsEnd);
  return packet;
}

OutPacket CreateMobForceAtom(
    const uint32_t character_id, const uint32_t mob_id,
    const std::span<const uint32_t> targets, const int32_t skill_id,
    const std::span<const game::combat::ForceAtomInfo> atoms,
    const game::combat::ForceAtomRect& rect, const int32_t item_id) {
  // 0x7B456F: nonzero reads the owner id before the mob id
  constexpr uint8_t kFromMob = 1;
  // OnCreateForceAtom 0x7B4520 reads it, a mob's type 11 never uses it
  constexpr uint8_t kToMob = 1;
  // 0x7B46CE: each atom follows a nonzero u8, a zero one ends the list
  constexpr uint8_t kMoreAtoms = 1;
  constexpr uint8_t kAtomsEnd = 0;
  OutPacket packet(opcode::Server::kCreateForceAtom);
  packet.Encode1(kFromMob);
  packet.Encode4(character_id);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(
      std::to_underlying(game::combat::ForceAtomType::kMark)));
  packet.Encode1(kToMob);
  packet.Encode4(static_cast<uint32_t>(targets.size()));
  for (const uint32_t target : targets) {
    packet.Encode4(target);
  }
  packet.Encode4(static_cast<uint32_t>(skill_id));
  for (const game::combat::ForceAtomInfo& atom : atoms) {
    packet.Encode1(kMoreAtoms);
    atom.Encode(packet);
  }
  packet.Encode1(kAtomsEnd);
  packet.Encode4(static_cast<uint32_t>(rect.left));
  packet.Encode4(static_cast<uint32_t>(rect.top));
  packet.Encode4(static_cast<uint32_t>(rect.right));
  packet.Encode4(static_cast<uint32_t>(rect.bottom));
  // CForceAtom::CreateForceAtom 0x8A52B0 draws it with GetItemProp
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket CreateUserForceAtomTargets(
    const uint32_t character_id, const game::combat::ForceAtomType type,
    const std::span<const uint32_t> targets, const int32_t skill_id,
    const std::span<const game::combat::ForceAtomInfo> atoms) {
  // 0x7B456F: zero, the atoms start at the owner
  constexpr uint8_t kNotFromMob = 0;
  // 0x7B45F3 -> CField::CreateForceAtom a7: the atoms fly at mobs
  constexpr uint8_t kToMob = 1;
  // 0x7B46CE: each atom follows a nonzero u8, a zero one ends the list
  constexpr uint8_t kMoreAtoms = 1;
  constexpr uint8_t kAtomsEnd = 0;
  OutPacket packet(opcode::Server::kCreateForceAtom);
  packet.Encode1(kNotFromMob);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  packet.Encode1(kToMob);
  packet.Encode4(static_cast<uint32_t>(targets.size()));
  for (const uint32_t target : targets) {
    packet.Encode4(target);
  }
  packet.Encode4(static_cast<uint32_t>(skill_id));
  for (const game::combat::ForceAtomInfo& atom : atoms) {
    packet.Encode1(kMoreAtoms);
    atom.Encode(packet);
  }
  packet.Encode1(kAtomsEnd);
  return packet;
}

OutPacket CreateMobForceAtomToMob(const uint32_t character_id,
                                  const uint32_t mob_id,
                                  const game::combat::ForceAtomType type,
                                  const uint32_t target_mob_id,
                                  const int32_t skill_id,
                                  const game::combat::ForceAtomInfo& atom) {
  // 0x7B456F: nonzero reads the owner id before the mob id
  constexpr uint8_t kFromMob = 1;
  // 0x7B45F3 -> CField::CreateForceAtom a7: the atom flies at a mob
  constexpr uint8_t kToMob = 1;
  // 0x7B46CE: each atom follows a nonzero u8, a zero one ends the list
  constexpr uint8_t kMoreAtoms = 1;
  constexpr uint8_t kAtomsEnd = 0;
  OutPacket packet(opcode::Server::kCreateForceAtom);
  packet.Encode1(kFromMob);
  packet.Encode4(character_id);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  packet.Encode1(kToMob);
  packet.Encode4(target_mob_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(kMoreAtoms);
  atom.Encode(packet);
  packet.Encode1(kAtomsEnd);
  return packet;
}

OutPacket CreateRectForceAtom(const uint32_t character_id,
                              const game::combat::ForceAtomType type,
                              const uint32_t target_mob_id,
                              const int32_t skill_id,
                              const game::combat::ForceAtomInfo& atom,
                              const game::combat::ForceAtomRect& rect) {
  OutPacket packet =
      CreateForceAtom(character_id, type, target_mob_id, skill_id, atom);
  packet.Encode4(static_cast<uint32_t>(rect.left));
  packet.Encode4(static_cast<uint32_t>(rect.top));
  packet.Encode4(static_cast<uint32_t>(rect.right));
  packet.Encode4(static_cast<uint32_t>(rect.bottom));
  return packet;
}

OutPacket CreateMobForceAtomToPoint(const uint32_t character_id,
                                    const uint32_t mob_id,
                                    const game::combat::ForceAtomType type,
                                    const uint32_t target_mob_id,
                                    const int32_t skill_id,
                                    const game::combat::ForceAtomInfo& atom,
                                    const int32_t x, const int32_t y) {
  OutPacket packet = CreateMobForceAtomToMob(character_id, mob_id, type,
                                             target_mob_id, skill_id, atom);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  return packet;
}

OutPacket BlowWeather(const int32_t item_id, const std::string_view text) {
  OutPacket packet(opcode::Server::kBlowWeather);
  packet.Encode4(static_cast<uint32_t>(item_id));
  if (item_id != 0) {
    packet.EncodeStr(text);
  }
  return packet;
}

OutPacket SetMapTagedObjectVisible(
    const std::span<const TaggedObjectVisible> objects) {
  OutPacket packet(opcode::Server::kSetMapTagedObjectVisible);
  const size_t count =
      std::min<size_t>(objects.size(), std::numeric_limits<uint8_t>::max());
  packet.Encode1(static_cast<uint8_t>(count));
  for (const TaggedObjectVisible& object : objects.first(count)) {
    packet.EncodeStr(object.tag);
    packet.Encode1(object.visible ? 1 : 0);
  }
  return packet;
}

OutPacket SetMapTaggedObjectSmoothVisible(
    const std::span<const TaggedObjectVisible> objects) {
  OutPacket packet(opcode::Server::kSetMapTaggedObjectSmoothVisible);
  packet.Encode4(static_cast<uint32_t>(objects.size()));
  for (const TaggedObjectVisible& object : objects) {
    packet.EncodeStr(object.tag);
    packet.Encode1(object.visible ? 1 : 0);
  }
  return packet;
}

OutPacket FootHoldOnOff(const std::span<const FootholdOnOff> footholds) {
  OutPacket packet(opcode::Server::kFootHoldOnOff);
  packet.Encode4(static_cast<uint32_t>(footholds.size()));
  for (const FootholdOnOff& foothold : footholds) {
    packet.Encode4(static_cast<uint32_t>(foothold.foothold_id));
    packet.Encode1(foothold.off ? 1 : 0);
  }
  return packet;
}

OutPacket WitchtowerScore(const uint8_t score) {
  OutPacket packet(opcode::Server::kWitchtowerScore);
  packet.Encode1(score);
  return packet;
}

OutPacket SmartMobNotice(const uint32_t type, const uint32_t kind,
                         const uint32_t index, const std::string_view text) {
  OutPacket packet(opcode::Server::kSmartMobNotice);
  packet.Encode4(type);
  packet.Encode4(game::constants::kUnknownSmartMobNoticeUnused);
  packet.Encode4(kind);
  packet.Encode4(index);
  packet.EncodeStr(text);
  return packet;
}

OutPacket MobChaseEffectSet(const uint32_t character_id, const bool show,
                            const uint32_t mob_id) {
  OutPacket packet(opcode::Server::kMobChaseEffectSet);
  packet.Encode4(character_id);
  packet.Encode2(static_cast<uint16_t>(show));
  packet.Encode4(mob_id);
  return packet;
}

}  // namespace lonems::net::packets::field
