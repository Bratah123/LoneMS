#ifndef LONEMS_NET_PACKETS_FIELD_FIELD_STATE_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_FIELD_STATE_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::field_state {

// CField::OnFieldStateCreate 0x78EC20 switch on type - 1
enum class FieldStateType : int32_t {
  kHundredBingo = 1,
  kHundredRps = 2,
  kPhotographyGame = 3,
  kGroupDance = 4,
};

// CFieldState_HundredBingo::OnGameState 0x895A80 acts on these
enum class HundredBingoGameState : int32_t {
  // Destroys the card, the rank and the host panel, restores the BGM
  kEnd = 0,
  kRoundStart = 4,
  kRoundFinish = 6,
};

// CFieldState_HundredBingo::OnAddRank 0x894900 ranks a nonzero result
enum class HundredBingoRankResult : int32_t {
  // CUIThemeWorldBingo::CheckBingoAck 0x888650 enables the button again
  kRefused = 0,
  kAccepted = 1,
};

// CUIThemeWorldBingo::CheckNumberAck 0x889EB0 lights one line per entry
enum class HundredBingoLine : int32_t {
  kRow = 0,
  kColumn = 1,
  kDiagonal = 2,
  kAntiDiagonal = 3,
};

// CFieldState_HundredRps::OnGameState 0x898D40 acts on these
enum class HundredRpsGameState : int32_t {
  // Destroys the window, restores the BGM
  kEnd = 0,
  kRound = 4,
  // A 3999 ms countdown
  kCountDown = 5,
  // Buttons on. The client sends nothing when its 10 s run out
  kSelect = 6,
  kNoMoreInput = 8,
};

// CUIStarPlanetHundredRps::OnCreate 0x89A490: select = button id - 2000
enum class HundredRpsSelect : int32_t {
  kRock = 0,
  kPaper = 1,
  kScissors = 2,
  // SetUserSelectRps 0x896360 shows no hand above 2
  kNone = 3,
};

// CUIStarPlanetHundredRps::SetResultEffect 0x8989B0. A lose closes it
enum class HundredRpsResult : int32_t {
  kWin = 0,
  kDraw = 1,
  kLose = 2,
};

// CFieldState_HundredRps::OnSelectEffect 0x89A3E0: 3 shows the hand
enum class HundredRpsUserState : int32_t {
  kWin = 0,
  kDraw = 1,
  kLose = 2,
  kPlaying = 3,
};

// CFieldState_PhotographyGame::OnGameState 0x89B940 acts on 0 only
enum class PhotographyGameState : int32_t {
  kRestoreBgm = 0,
};

// CStarPlanetInvitationMan::OnRegisterInvitationAck 0xCFE720
enum class InvitationRegisterResult : int32_t {
  kClosed = 0,
  // CUIStarPlanetInvitationWaiting, UI 223
  kWaiting = 1,
};

// One player's head, the four i32 of HundredRpsSelectEffect
struct HundredRpsUserView {
  uint32_t character_id = 0;
  HundredRpsUserState state = HundredRpsUserState::kPlaying;
  HundredRpsSelect select = HundredRpsSelect::kNone;
};

// The world event flag that refuses the cash shop, and the picture
[[nodiscard]] OutPacket StarPlanetScreenWorldEventShow(FieldStateType number);
[[nodiscard]] OutPacket StarPlanetScreenWorldEventHide();
[[nodiscard]] OutPacket FieldStateCreate(FieldStateType type);
[[nodiscard]] OutPacket FieldStateRemove();

// Dropped by the client before the card and the round start
[[nodiscard]] OutPacket HundredBingoHostNumber(int32_t number,
                                               int32_t remaining);
[[nodiscard]] OutPacket HundredBingoAddRank(HundredBingoRankResult result,
                                            uint32_t character_id,
                                            std::string_view name,
                                            int32_t round);
[[nodiscard]] OutPacket HundredBingoCheckNumberAck(
    int32_t cell, int32_t number, std::span<const HundredBingoLine> lines);
[[nodiscard]] OutPacket HundredBingoGameStatePacket(HundredBingoGameState state,
                                                    int32_t round);
// The card, before the round start
[[nodiscard]] OutPacket HundredBingoStartGame(std::span<const int32_t> card);

// Creates the window
[[nodiscard]] OutPacket HundredRpsStart(int32_t round, int32_t max_round);
[[nodiscard]] OutPacket HundredRpsGameStatePacket(HundredRpsGameState state,
                                                  int32_t round);
[[nodiscard]] OutPacket HundredRpsResultPacket(HundredRpsSelect server_select,
                                               HundredRpsSelect user_select,
                                               HundredRpsResult result,
                                               bool final_round);
[[nodiscard]] OutPacket HundredRpsRoundResult(int32_t round, int32_t win_users,
                                              int32_t total_users);
[[nodiscard]] OutPacket HundredRpsSelectEffect(const HundredRpsUserView& user);
// The heads of the players for a user who enters mid-game
[[nodiscard]] OutPacket HundredRpsEnterIntrusionUser(
    std::span<const HundredRpsUserView> users);

// A forced action on the NPC of that template, for duration_ms
[[nodiscard]] OutPacket PhotographyNpcAction(int32_t npc_template_id,
                                             std::string_view action,
                                             int32_t duration_ms);
[[nodiscard]] OutPacket PhotographyGameStatePacket(PhotographyGameState state);

// The clickable head effect, gone after limit_seconds
[[nodiscard]] OutPacket StarPlanetInvitationRunMatching(
    int32_t invitation_type, int32_t limit_seconds, std::string_view mark_uol,
    std::string_view effect_uol);
// Drops the head effect first
[[nodiscard]] OutPacket StarPlanetInvitationRegisterAck(
    int32_t invitation_type, InvitationRegisterResult result);
// Closes the waiting window
[[nodiscard]] OutPacket StarPlanetInvitationEnd();

}  // namespace lonems::net::packets::field_state

#endif  // LONEMS_NET_PACKETS_FIELD_FIELD_STATE_PACKET_H_
