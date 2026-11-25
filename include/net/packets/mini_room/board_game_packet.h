#ifndef LONEMS_NET_PACKETS_MINI_ROOM_BOARD_GAME_PACKET_H_
#define LONEMS_NET_PACKETS_MINI_ROOM_BOARD_GAME_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/constants/social/mini_room_constants.h"
#include "game/mini_room/board_game/multi_yut_game.h"
#include "game/mini_room/board_game/one_card.h"
#include "game/mini_room/board_game/tenth_anni_board_game.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::net::packets::board_game {

// CP 321/165 second byte, the three COneCardGameRoomDlg senders
enum class OneCardRequest : uint8_t {
  kPutCard = 0,
  kGetCard = 1,
  kChangeColor = 2,
};

// COneCardGameRoomDlg::OnEffectResult 0xB9F450 u8 sub
enum class OneCardEffect : uint8_t {
  kShuffle = 0,
  kSingleDeck = 1,
  kFlame = 2,
  kDefense = 3,
  kBreakDefense = 4,
  kBankrupt = 5,
};

// COneCardGameRoomDlg::OnShowScreenEffect 0xB99BE0: Effect/screeneff/<name>
namespace one_card_screen {
inline constexpr std::string_view kOz = "oz";
inline constexpr std::string_view kMihile = "michael";
inline constexpr std::string_view kIrena = "irina";
inline constexpr std::string_view kHawkeye = "hawkeye";
inline constexpr std::string_view kEckhart = "icart";
inline constexpr std::string_view kVictory = "victory";
inline constexpr std::string_view kGameOver = "gameover";
inline constexpr std::string_view kLastCard = "lastcard";
inline constexpr std::string_view kReverseTurn = "reverseTurn";
}  // namespace one_card_screen

// COneCardGameRoomDlg::OnButtonClicked 0xB90BC0 sends buttons 1000 to 1004
inline constexpr uint32_t kOneCardEmotionButtonFirst = 1000;
// MyCharacterSlot holds five emotion buttons, Effect/emotion/0 to 4
inline constexpr uint32_t kOneCardEmotionCount = 5;

// One player of LP 1094/119, the record of game 1
struct OneCardSlotScore {
  uint32_t character_id = 0;
  int32_t play_count = 0;
  int32_t win_count = 0;
  int32_t customizing = 0;
};

// LP 1094/20 for types 10, 12 and 16: users by slot, each one present
[[nodiscard]] OutPacket BoardGameEnterResult(
    game::constants::MiniRoomType type, uint8_t my_slot,
    std::span<const lonems::user::User* const> users);

// LP 1094/119 COneCardGameRoomDlg::OnStart 0xB9DB60
[[nodiscard]] OutPacket OneCardStart(std::span<const OneCardSlotScore> scores);
// LP 1094/167 OnPutCardResult 0xB9DD80. Character 0 removes no fan card
[[nodiscard]] OutPacket OneCardPutCardResult(
    uint32_t character_id, uint32_t sn, game::mini_room::OneCardTemplate card,
    bool below_top);
// LP 1094/168 OnGetCardResult 0xB9DC90, the drawer's own view
[[nodiscard]] OutPacket OneCardGetCardResult(
    uint32_t character_id, std::span<const game::mini_room::OneCardHeld> cards);
// LP 1094/168 for the other players: the faces and serials stay hidden
[[nodiscard]] OutPacket OneCardGetCardResultHidden(uint32_t character_id,
                                                   uint8_t count);
// LP 1094/169 OnChangeColorResult 0xB9D420
[[nodiscard]] OutPacket OneCardChangeColorResult(
    bool irena, game::mini_room::OneCardColor color);
// LP 1094/170 OnUserPossibleAction 0xB9D1D0
[[nodiscard]] OutPacket OneCardUserPossibleAction(
    uint8_t seconds, uint32_t character_id, bool can_draw, bool clockwise,
    std::span<const uint32_t> playable);
// LP 1094/171 OnShowScreenEffect 0xB99BE0
[[nodiscard]] OutPacket OneCardScreenEffect(std::string_view name);
// LP 1094/172 subs 0 and 1
[[nodiscard]] OutPacket OneCardDeckEffect(OneCardEffect effect);
// LP 1094/172 sub 2, OnCreateFlameEffect 0xB9A000 adds count flames
[[nodiscard]] OutPacket OneCardFlameEffect(uint8_t count);
// LP 1094/172 subs 3 and 4, a shield on the character
[[nodiscard]] OutPacket OneCardShieldEffect(OneCardEffect effect,
                                            uint32_t character_id);
// LP 1094/172 sub 5 OnBankruptEffect 0xB9E5E0: left shows 12298, else 12279
[[nodiscard]] OutPacket OneCardBankruptEffect(uint32_t character_id, bool left);
// LP 1094/173 OnEmotion 0xB9A830
[[nodiscard]] OutPacket OneCardEmotionResult(uint32_t character_id,
                                             uint32_t emotion);
// LP 1094/2 OnChangeColorRequest 0xB98FD0: the colour popup
[[nodiscard]] OutPacket OneCardChangeColorRequest(
    uint32_t seconds, std::span<const game::mini_room::OneCardColor> colors);

// One move of LP 1094/131 and 132, DecodeChosePositionPacket 0xB43840
struct MultiYutChosenMove {
  uint8_t piece = 0;
  uint32_t character_id = 0;
  // kYutNoNode for a straight walk, else the corner the walk turns at
  uint8_t junction = game::mini_room::kYutNoNode;
  uint8_t target = 0;
  uint8_t caught = game::mini_room::kYutNoPiece;
  uint8_t joined = game::mini_room::kYutNoPiece;
};

// LP 1094/119 CMultiYutGameDlg::OnUserStart 0xB45BF0
[[nodiscard]] OutPacket MultiYutUserStart(game::mini_room::MultiYutState state,
                                          int32_t seconds);
// LP 1094/122 OnDice 0xB43360, the thrower's view with its held throws
[[nodiscard]] OutPacket MultiYutDice(
    game::mini_room::YutThrow thrown, game::mini_room::MultiYutState next,
    uint32_t character_id, int32_t seconds,
    std::span<const game::mini_room::YutThrow> held);
// LP 1094/122 for the other player, whose client stops after the thrower
[[nodiscard]] OutPacket MultiYutOppDice(game::mini_room::YutThrow thrown,
                                        game::mini_room::MultiYutState next,
                                        uint32_t character_id, int32_t seconds);
// LP 1094/123 OnResult 0xB3E620
[[nodiscard]] OutPacket MultiYutResultAck(
    game::mini_room::MultiYutResult result);
// LP 1094/124 OnLeave 0xB3E9A0: every avatar but kept_slot's is removed
[[nodiscard]] OutPacket MultiYutLeave(
    uint32_t kept_slot, game::mini_room::MultiYutLeaveNotice notice);
// LP 1094/126 OnYourTurn 0xB3E490
[[nodiscard]] OutPacket MultiYutYourTurn(uint32_t character_id);
// LP 1094/129 OnSelectedPiece 0xB43560
[[nodiscard]] OutPacket MultiYutSelectedPiece(
    game::mini_room::MultiYutState state,
    std::span<const game::mini_room::MultiYutTarget> targets);
// LP 1094/131 OnChosePosition 0xB43A30, the mover's own walk
[[nodiscard]] OutPacket MultiYutChosePosition(
    const MultiYutChosenMove& move, int32_t seconds,
    std::span<const game::mini_room::YutThrow> held);
// LP 1094/132 OnOppChosePosition 0xB43AD0
[[nodiscard]] OutPacket MultiYutOppChosePosition(
    const MultiYutChosenMove& move,
    std::span<const game::mini_room::YutThrow> held);
// LP 1094/134 OnFinishMovePiece 0xB3E610
[[nodiscard]] OutPacket MultiYutFinishMovePiece(
    game::mini_room::MultiYutState state);
// LP 1094/138 OnReSelect 0xB3FF50
[[nodiscard]] OutPacket MultiYutReSelect(game::mini_room::MultiYutState state);

// LP 1094/119 CTenthAnniBoardGameDlg::OnUserStart 0xD8B9E0
[[nodiscard]] OutPacket TenthAnniUserStart(
    std::span<const game::mini_room::TenthAnniSlotStart,
              game::mini_room::kTenthAnniSeats> slots,
    uint8_t turn);
// LP 1094/122 OnDice 0xD82F80, every client walks the turn slot's avatar
[[nodiscard]] OutPacket TenthAnniDice(uint8_t dice1, uint8_t dice2,
                                      uint8_t turn, uint8_t from, uint8_t to);
// LP 1094/123 OnResult 0xD8AC80
[[nodiscard]] OutPacket TenthAnniResultAck(
    game::mini_room::TenthAnniResult result);
// LP 1094/142 OnAtPos 0xD91210, a kind with no payload
[[nodiscard]] OutPacket TenthAnniAtPos(uint8_t slot,
                                       game::mini_room::TenthAnniAtPos kind);
// LP 1094/142 kinds 1, 3, 7: the monster dialog with its cost
[[nodiscard]] OutPacket TenthAnniAtPosPrompt(
    uint8_t slot, game::mini_room::TenthAnniAtPos kind, uint16_t value);
// LP 1094/142 kinds 5, 6: the receiver's next state
[[nodiscard]] OutPacket TenthAnniAtPosState(
    uint8_t slot, game::mini_room::TenthAnniAtPos kind,
    game::mini_room::TenthAnniState state);
// LP 1094/142 kind 8 cards 9 and 10
[[nodiscard]] OutPacket TenthAnniAtPosCard(uint8_t slot,
                                           game::mini_room::TenthAnniCard card);
// LP 1094/142 kind 8 card 0: the shield shows on shield_slot
[[nodiscard]] OutPacket TenthAnniAtPosShield(uint8_t slot, uint8_t shield_slot);
// LP 1094/142 kind 8 card 1: the receiver's state, 6 to pick any cell
[[nodiscard]] OutPacket TenthAnniAtPosMove(
    uint8_t slot, game::mini_room::TenthAnniState state);
// LP 1094/142 kind 8 cards 2 to 8: the cells the receiver may pick
[[nodiscard]] OutPacket TenthAnniAtPosCells(uint8_t slot,
                                            game::mini_room::TenthAnniCard card,
                                            std::span<const uint8_t> cells);
// LP 1094/144 OnTame 0xD8DD60
[[nodiscard]] OutPacket TenthAnniTame(
    game::mini_room::TenthAnniTameFlag flag, uint8_t owner, uint8_t cell,
    uint8_t reinforce, uint32_t other,
    const game::mini_room::TenthAnniHpBlock& hp);
// LP 1094/145 OnChangedState 0xD77DE0: closes any monster dialog
[[nodiscard]] OutPacket TenthAnniChangedState(
    std::span<const game::mini_room::TenthAnniState,
              game::mini_room::kTenthAnniSeats> states,
    uint8_t turn);
// LP 1094/146 OnChangedHP 0xD8E7A0
[[nodiscard]] OutPacket TenthAnniChangedHp(
    const game::mini_room::TenthAnniHpBlock& hp);
// LP 1094/148 kind 1 OnSelectCellAck 0xD7F250: every client walks
[[nodiscard]] OutPacket TenthAnniSelectCellMove(uint8_t from, uint8_t to);
// LP 1094/148 kinds 2 to 8: the monster dialog for the picked cell
[[nodiscard]] OutPacket TenthAnniSelectCellPrompt(
    game::mini_room::TenthAnniCard kind, uint16_t value, uint8_t cell);
// LP 1094/150 OnDieAck 0xD8F580
[[nodiscard]] OutPacket TenthAnniDie(
    uint8_t slot, const game::mini_room::TenthAnniHpBlock& hp);
// LP 1094/151 OnDestroyedShieldAck 0xD8E7B0
[[nodiscard]] OutPacket TenthAnniDestroyedShield(uint8_t slot);
// LP 1094/152 OnEffectAck 0xD8E960: the card announcement
[[nodiscard]] OutPacket TenthAnniEffect(game::mini_room::TenthAnniCard card,
                                        int32_t slot);
// LP 1094/153 OnHP_Ack 0xD8EE20
[[nodiscard]] OutPacket TenthAnniHpSync(
    const game::mini_room::TenthAnniHpBlock& hp);
// LP 1094/154 OnSpecialEffect 0xD7F6D0: draws or clears marks on cells
[[nodiscard]] OutPacket TenthAnniSpecialEffect(
    game::mini_room::TenthAnniSpecialEffect type, bool show,
    std::span<const uint8_t> cells);

}  // namespace lonems::net::packets::board_game

#endif  // LONEMS_NET_PACKETS_MINI_ROOM_BOARD_GAME_PACKET_H_
