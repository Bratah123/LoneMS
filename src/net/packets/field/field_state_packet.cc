#include "net/packets/field/field_state_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field_state {

namespace {

// CNpc::SetStarPlanetScreenWorldEvent 0xB5B3C0 reads no number at show 0
constexpr int32_t kScreenWorldEventHiddenNumber = 0;
// CFieldState_HundredBingo::OnStartGame 0x893D50 reads and drops four i32
constexpr int32_t kUnknownBingoStartGameHead = 0;
constexpr int32_t kUnknownBingoStartGameHeadCount = 4;
// CFieldState_HundredBingo::OnAddRank 0x894900 reads and drops the last i32
constexpr int32_t kUnknownBingoAddRankTail = 0;
// CFieldState_HundredRps::OnSelectEffect 0x89A3E0 drops the fourth i32
constexpr int32_t kUnknownRpsSelectEffectTail = 0;
// CFieldState_PhotographyGame::OnNpcAction 0x89B9B0 drops the first i32
constexpr int32_t kUnknownPhotoNpcActionHead = 0;
// CFieldState_PhotographyGame::OnNpcAction 0x89B9B0 drops the last u8
constexpr uint8_t kUnknownPhotoNpcActionTail = 0;
// CStarPlanetInvitationMan::OnEndInvitation 0xCFDC70 drops its one i32
constexpr int32_t kUnknownInvitationEndArg = 0;

void EncodeRpsUser(OutPacket& packet, const HundredRpsUserView& user) {
  packet.Encode4(user.character_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(user.state)));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(user.select)));
  packet.Encode4(static_cast<uint32_t>(kUnknownRpsSelectEffectTail));
}

OutPacket ScreenWorldEvent(const bool show, const int32_t number) {
  OutPacket packet(opcode::Server::kStarPlanetScreenWorldEvent);
  packet.Encode4(show ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(number));
  return packet;
}

}  // namespace

// CField::OnStarPlanetScreenWorldEvent 0x7888D0
OutPacket StarPlanetScreenWorldEventShow(const FieldStateType number) {
  return ScreenWorldEvent(true, std::to_underlying(number));
}

OutPacket StarPlanetScreenWorldEventHide() {
  return ScreenWorldEvent(false, kScreenWorldEventHiddenNumber);
}

OutPacket FieldStateCreate(const FieldStateType type) {
  OutPacket packet(opcode::Server::kFieldStateCreate);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  return packet;
}

OutPacket FieldStateRemove() {
  return OutPacket(opcode::Server::kFieldStateRemove);
}

// CFieldState_HundredBingo::OnHostNumber 0x8915F0
OutPacket HundredBingoHostNumber(const int32_t number,
                                 const int32_t remaining) {
  OutPacket packet(opcode::Server::kStarPlanetHBingoHostNumber);
  packet.Encode4(static_cast<uint32_t>(number));
  packet.Encode4(static_cast<uint32_t>(remaining));
  return packet;
}

OutPacket HundredBingoAddRank(const HundredBingoRankResult result,
                              const uint32_t character_id,
                              const std::string_view name,
                              const int32_t round) {
  OutPacket packet(opcode::Server::kStarPlanetHBingoAddRank);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  packet.Encode4(character_id);
  packet.EncodeStr(name);
  packet.Encode4(static_cast<uint32_t>(round));
  packet.Encode4(static_cast<uint32_t>(kUnknownBingoAddRankTail));
  return packet;
}

// CFieldState_HundredBingo::OnCheckNumberAck 0x88A570
OutPacket HundredBingoCheckNumberAck(
    const int32_t cell, const int32_t number,
    const std::span<const HundredBingoLine> lines) {
  OutPacket packet(opcode::Server::kStarPlanetHBingoCheckNumberAck);
  packet.Encode4(static_cast<uint32_t>(cell));
  packet.Encode4(static_cast<uint32_t>(number));
  packet.Encode4(static_cast<uint32_t>(lines.size()));
  for (const HundredBingoLine line : lines) {
    packet.Encode4(static_cast<uint32_t>(std::to_underlying(line)));
  }
  return packet;
}

OutPacket HundredBingoGameStatePacket(const HundredBingoGameState state,
                                      const int32_t round) {
  OutPacket packet(opcode::Server::kStarPlanetHBingoGameState);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(state)));
  packet.Encode4(static_cast<uint32_t>(round));
  return packet;
}

OutPacket HundredBingoStartGame(const std::span<const int32_t> card) {
  OutPacket packet(opcode::Server::kStarPlanetHBingoBingoGame);
  for (int32_t index = 0; index < kUnknownBingoStartGameHeadCount; ++index) {
    packet.Encode4(static_cast<uint32_t>(kUnknownBingoStartGameHead));
  }
  packet.Encode4(static_cast<uint32_t>(card.size()));
  for (const int32_t number : card) {
    packet.Encode4(static_cast<uint32_t>(number));
  }
  return packet;
}

// CFieldState_HundredRps::OnStart 0x89A320
OutPacket HundredRpsStart(const int32_t round, const int32_t max_round) {
  OutPacket packet(opcode::Server::kStarPlanetHRpsGame);
  packet.Encode4(static_cast<uint32_t>(round));
  packet.Encode4(static_cast<uint32_t>(max_round));
  return packet;
}

OutPacket HundredRpsGameStatePacket(const HundredRpsGameState state,
                                    const int32_t round) {
  OutPacket packet(opcode::Server::kStarPlanetHRpsGameState);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(state)));
  packet.Encode4(static_cast<uint32_t>(round));
  return packet;
}

// CFieldState_HundredRps::OnResult 0x899510
OutPacket HundredRpsResultPacket(const HundredRpsSelect server_select,
                                 const HundredRpsSelect user_select,
                                 const HundredRpsResult result,
                                 const bool final_round) {
  OutPacket packet(opcode::Server::kStarPlanetHRpsResult);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(server_select)));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(user_select)));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  packet.Encode4(final_round ? 1 : 0);
  return packet;
}

// CFieldState_HundredRps::OnRoundResult 0x896640
OutPacket HundredRpsRoundResult(const int32_t round, const int32_t win_users,
                                const int32_t total_users) {
  OutPacket packet(opcode::Server::kStarPlanetHRpsRoundResult);
  packet.Encode4(static_cast<uint32_t>(round));
  packet.Encode4(static_cast<uint32_t>(win_users));
  packet.Encode4(static_cast<uint32_t>(total_users));
  return packet;
}

OutPacket HundredRpsSelectEffect(const HundredRpsUserView& user) {
  OutPacket packet(opcode::Server::kStarPlanetHRpsSelectEffect);
  EncodeRpsUser(packet, user);
  return packet;
}

// CFieldState_HundredRps::OnEnterIntrusionUser 0x89A430
OutPacket HundredRpsEnterIntrusionUser(
    const std::span<const HundredRpsUserView> users) {
  OutPacket packet(opcode::Server::kStarPlanetHRpsEnterIntrusionUser);
  packet.Encode4(static_cast<uint32_t>(users.size()));
  for (const HundredRpsUserView& user : users) {
    EncodeRpsUser(packet, user);
  }
  return packet;
}

OutPacket PhotographyNpcAction(const int32_t npc_template_id,
                               const std::string_view action,
                               const int32_t duration_ms) {
  OutPacket packet(opcode::Server::kStarPlanetPhotoGameNpcAction);
  packet.Encode4(static_cast<uint32_t>(kUnknownPhotoNpcActionHead));
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  packet.EncodeStr(action);
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  packet.Encode1(kUnknownPhotoNpcActionTail);
  return packet;
}

OutPacket PhotographyGameStatePacket(const PhotographyGameState state) {
  OutPacket packet(opcode::Server::kStarPlanetPhotoGameState);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(state)));
  return packet;
}

// CStarPlanetInvitationMan::OnRunMatchingInvitation 0xCFED00
OutPacket StarPlanetInvitationRunMatching(const int32_t invitation_type,
                                          const int32_t limit_seconds,
                                          const std::string_view mark_uol,
                                          const std::string_view effect_uol) {
  OutPacket packet(opcode::Server::kStarPlanetInvitationRunMatching);
  packet.Encode4(static_cast<uint32_t>(invitation_type));
  packet.Encode4(static_cast<uint32_t>(limit_seconds));
  packet.EncodeStr(mark_uol);
  packet.EncodeStr(effect_uol);
  return packet;
}

OutPacket StarPlanetInvitationRegisterAck(
    const int32_t invitation_type, const InvitationRegisterResult result) {
  OutPacket packet(opcode::Server::kStarPlanetInvitationRegisterAck);
  packet.Encode4(static_cast<uint32_t>(invitation_type));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  return packet;
}

OutPacket StarPlanetInvitationEnd() {
  OutPacket packet(opcode::Server::kStarPlanetInvitationEnd);
  packet.Encode4(static_cast<uint32_t>(kUnknownInvitationEndArg));
  return packet;
}

}  // namespace lonems::net::packets::field_state
