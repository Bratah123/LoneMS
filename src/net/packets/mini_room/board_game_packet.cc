#include "net/packets/mini_room/board_game_packet.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/mini_room/board_game/multi_yut_game.h"
#include "game/mini_room/board_game/one_card.h"
#include "game/mini_room/board_game/tenth_anni_board_game.h"
#include "game/star_planet/star_planet.h"
#include "net/packet.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "user/user.h"

namespace lonems::net::packets::board_game {

namespace {

using game::constants::MiniRoomAction;
using game::constants::MiniRoomType;
using game::constants::StarPlanetMiniGame;

// OnEnterResultBase 0xAA1C30 ends the slot list at a negative slot
constexpr uint8_t kBoardGameSlotListEnd = 0xFF;
// MakeSlotScore 0xB9D770 reads the second u32 of each player and drops it
constexpr uint32_t kUnknownOneCardSlotScore = 0;
// OnGetCardResult 0xB9DC90 reads another player's serials and faces unused
constexpr uint32_t kHiddenOneCardSn = 0;
constexpr game::mini_room::OneCardTemplate kHiddenOneCard{};
// CMultiYutGameDlg::OnUserStart 0xB45BF0 reads the first byte and drops it
constexpr uint8_t kUnknownMultiYutUserStart0 = 0;
// CMultiYutGameDlg::OnDice 0xB43360 re-places this many own pieces
constexpr uint8_t kMultiYutRefreshedPieces = 0;

// CMultiYutGameDlg::DecodeChosePositionPacket 0xB43840 u8 kind
enum class MultiYutMoveKind : uint8_t {
  kDirect = 0,
  kViaJunction = 1,
};

void EncodeYutThrow(OutPacket& packet, const game::mini_room::YutThrow thrown) {
  packet.Encode1(static_cast<uint8_t>(std::to_underlying(thrown)));
}

// CMultiYutGameDlg::ReadHistoryInfo 0xB432D0
void EncodeYutHeld(OutPacket& packet,
                   const std::span<const game::mini_room::YutThrow> held) {
  packet.Encode1(static_cast<uint8_t>(held.size()));
  for (const game::mini_room::YutThrow thrown : held) {
    EncodeYutThrow(packet, thrown);
  }
}

bool YutThrowGrantsSeconds(const game::mini_room::YutThrow thrown) {
  return thrown == game::mini_room::YutThrow::kYut ||
         thrown == game::mini_room::YutThrow::kMo;
}

OutPacket MultiYutDiceHead(const game::mini_room::YutThrow thrown,
                           const game::mini_room::MultiYutState next,
                           const uint32_t character_id, const int32_t seconds) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgDiceAck);
  EncodeYutThrow(packet, thrown);
  packet.Encode1(std::to_underlying(next));
  packet.Encode4(character_id);
  if (YutThrowGrantsSeconds(thrown)) {
    packet.Encode4(static_cast<uint32_t>(seconds));
  }
  return packet;
}

OutPacket MultiYutChosePositionHead(const MiniRoomAction action,
                                    const MultiYutChosenMove& move) {
  OutPacket packet = mini_room::Action(action);
  packet.Encode1(move.piece);
  packet.Encode4(move.character_id);
  if (move.junction == game::mini_room::kYutNoNode) {
    packet.Encode1(std::to_underlying(MultiYutMoveKind::kDirect));
  } else {
    packet.Encode1(std::to_underlying(MultiYutMoveKind::kViaJunction));
    packet.Encode1(move.junction);
  }
  packet.Encode1(move.target);
  packet.Encode1(move.caught);
  return packet;
}

const game::character::StarPlanetGameRecord* GameRecordOf(
    const lonems::user::User& user, const StarPlanetMiniGame game) {
  return game::star_planet::FindStarPlanetGame(user.character_data().records(),
                                               game);
}

// COneCardGameRoomDlg::OnEnterResult 0xB91160: the ids in slot order
void EncodeOneCardTail(OutPacket& packet,
                       const std::span<const lonems::user::User* const> users) {
  packet.Encode1(static_cast<uint8_t>(users.size()));
  for (const lonems::user::User* user : users) {
    packet.Encode4(user->character_id());
  }
}

// CMultiYutGameDlg::OnEnterResult 0xB459C0, KMST YutGameScore
void EncodeYutTail(OutPacket& packet,
                   const std::span<const lonems::user::User* const> users) {
  packet.Encode4(static_cast<uint32_t>(users.size()));
  for (size_t slot = 0; slot < users.size(); ++slot) {
    const lonems::user::User& user = *users[slot];
    const game::character::StarPlanetGameRecord* record =
        GameRecordOf(user, StarPlanetMiniGame::kYut);
    packet.Encode4(user.character_id());
    packet.EncodeStr(user.character_data().character_stat().character_name);
    packet.Encode4(
        static_cast<uint32_t>(record != nullptr ? record->win_count : 0));
    packet.Encode4(
        static_cast<uint32_t>(record != nullptr ? record->lose_count : 0));
    packet.Encode4(
        static_cast<uint32_t>(record != nullptr ? record->draw_count : 0));
    packet.Encode4(record != nullptr ? record->option_selected : 0);
    packet.Encode4(static_cast<uint32_t>(slot));
  }
}

// CTenthAnniBoardGameDlg::OnEnterResult 0xD8D840, KMST TABGGameScore
void EncodeTenthAnniTail(
    OutPacket& packet, const std::span<const lonems::user::User* const> users) {
  packet.Encode4(static_cast<uint32_t>(users.size()));
  for (const lonems::user::User* user : users) {
    const game::character::StarPlanetGameRecord* record =
        GameRecordOf(*user, StarPlanetMiniGame::kMonsteropoly);
    packet.EncodeStr(user->character_data().character_stat().character_name);
    packet.Encode4(
        static_cast<uint32_t>(record != nullptr ? record->play_count : 0));
    packet.Encode4(
        static_cast<uint32_t>(record != nullptr ? record->rank_sum : 0));
  }
}

}  // namespace

OutPacket BoardGameEnterResult(
    const MiniRoomType type, const uint8_t my_slot,
    const std::span<const lonems::user::User* const> users) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kEnterResult);
  packet.Encode1(std::to_underlying(type));
  packet.Encode1(static_cast<uint8_t>(users.size()));
  packet.Encode1(my_slot);
  for (size_t slot = 0; slot < users.size(); ++slot) {
    const game::character::CharacterData& character =
        users[slot]->character_data();
    packet.Encode1(static_cast<uint8_t>(slot));
    character.MakeAvatarLook().Encode(packet);
    packet.EncodeStr(character.character_stat().character_name);
    packet.Encode2(static_cast<uint16_t>(character.character_stat().job));
  }
  packet.Encode1(kBoardGameSlotListEnd);
  switch (type) {
    case MiniRoomType::kOneCardGameRoom:
      EncodeOneCardTail(packet, users);
      break;
    case MiniRoomType::kMultiYutGame:
      EncodeYutTail(packet, users);
      break;
    case MiniRoomType::kTenthAnniBoardGame:
      EncodeTenthAnniTail(packet, users);
      break;
    default:
      break;
  }
  return packet;
}

OutPacket OneCardStart(const std::span<const OneCardSlotScore> scores) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgInitAck);
  packet.Encode4(static_cast<uint32_t>(scores.size()));
  for (const OneCardSlotScore& score : scores) {
    packet.Encode4(score.character_id);
    packet.Encode4(kUnknownOneCardSlotScore);
    packet.Encode4(static_cast<uint32_t>(score.play_count));
    packet.Encode4(static_cast<uint32_t>(score.win_count));
    packet.Encode4(static_cast<uint32_t>(score.customizing));
  }
  return packet;
}

OutPacket OneCardPutCardResult(const uint32_t character_id, const uint32_t sn,
                               const game::mini_room::OneCardTemplate card,
                               const bool below_top) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kOneCardPutCardResult);
  packet.Encode4(character_id);
  packet.Encode4(sn);
  card.Encode(packet);
  packet.Encode1(below_top ? 1 : 0);
  return packet;
}

OutPacket OneCardGetCardResult(
    const uint32_t character_id,
    const std::span<const game::mini_room::OneCardHeld> cards) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kOneCardGetCardResult);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(cards.size()));
  for (const game::mini_room::OneCardHeld& card : cards) {
    packet.Encode4(card.sn);
    game::mini_room::OneCardFace(card.face).Encode(packet);
  }
  return packet;
}

OutPacket OneCardGetCardResultHidden(const uint32_t character_id,
                                     const uint8_t count) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kOneCardGetCardResult);
  packet.Encode4(character_id);
  packet.Encode1(count);
  for (uint8_t index = 0; index < count; ++index) {
    packet.Encode4(kHiddenOneCardSn);
    kHiddenOneCard.Encode(packet);
  }
  return packet;
}

OutPacket OneCardChangeColorResult(const bool irena,
                                   const game::mini_room::OneCardColor color) {
  OutPacket packet =
      mini_room::Action(MiniRoomAction::kOneCardChangeColorResult);
  packet.Encode1(irena ? 1 : 0);
  packet.Encode1(std::to_underlying(color));
  return packet;
}

OutPacket OneCardUserPossibleAction(const uint8_t seconds,
                                    const uint32_t character_id,
                                    const bool can_draw, const bool clockwise,
                                    const std::span<const uint32_t> playable) {
  OutPacket packet =
      mini_room::Action(MiniRoomAction::kOneCardUserPossibleActionResult);
  packet.Encode1(seconds);
  packet.Encode4(character_id);
  packet.Encode1(can_draw ? 1 : 0);
  packet.Encode1(clockwise ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(playable.size()));
  for (const uint32_t sn : playable) {
    packet.Encode4(sn);
  }
  return packet;
}

OutPacket OneCardScreenEffect(const std::string_view name) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kOneCardScreenEffect);
  packet.EncodeStr(name);
  return packet;
}

OutPacket OneCardDeckEffect(const OneCardEffect effect) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kOneCardEffectResult);
  packet.Encode1(std::to_underlying(effect));
  return packet;
}

OutPacket OneCardFlameEffect(const uint8_t count) {
  OutPacket packet = OneCardDeckEffect(OneCardEffect::kFlame);
  packet.Encode1(count);
  return packet;
}

OutPacket OneCardShieldEffect(const OneCardEffect effect,
                              const uint32_t character_id) {
  OutPacket packet = OneCardDeckEffect(effect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket OneCardBankruptEffect(const uint32_t character_id, const bool left) {
  OutPacket packet = OneCardDeckEffect(OneCardEffect::kBankrupt);
  packet.Encode4(character_id);
  packet.Encode1(left ? 1 : 0);
  return packet;
}

OutPacket OneCardEmotionResult(const uint32_t character_id,
                               const uint32_t emotion) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kOneCardEmotionResult);
  packet.Encode4(character_id);
  packet.Encode4(emotion);
  return packet;
}

OutPacket OneCardChangeColorRequest(
    const uint32_t seconds,
    const std::span<const game::mini_room::OneCardColor> colors) {
  OutPacket packet =
      mini_room::Action(MiniRoomAction::kOneCardChangeColorRequest);
  packet.Encode4(seconds);
  packet.Encode1(static_cast<uint8_t>(colors.size()));
  for (const game::mini_room::OneCardColor color : colors) {
    packet.Encode1(std::to_underlying(color));
  }
  return packet;
}

OutPacket MultiYutUserStart(const game::mini_room::MultiYutState state,
                            const int32_t seconds) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgInitAck);
  packet.Encode1(kUnknownMultiYutUserStart0);
  packet.Encode1(std::to_underlying(state));
  packet.Encode4(static_cast<uint32_t>(seconds));
  return packet;
}

OutPacket MultiYutDice(const game::mini_room::YutThrow thrown,
                       const game::mini_room::MultiYutState next,
                       const uint32_t character_id, const int32_t seconds,
                       const std::span<const game::mini_room::YutThrow> held) {
  OutPacket packet = MultiYutDiceHead(thrown, next, character_id, seconds);
  EncodeYutHeld(packet, held);
  if (next == game::mini_room::MultiYutState::kCanDiceAndCanSelectPiece ||
      next == game::mini_room::MultiYutState::kCanSelectPiece) {
    packet.Encode1(kMultiYutRefreshedPieces);
  }
  return packet;
}

OutPacket MultiYutOppDice(const game::mini_room::YutThrow thrown,
                          const game::mini_room::MultiYutState next,
                          const uint32_t character_id, const int32_t seconds) {
  return MultiYutDiceHead(thrown, next, character_id, seconds);
}

OutPacket MultiYutResultAck(const game::mini_room::MultiYutResult result) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgResultAck);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket MultiYutLeave(const uint32_t kept_slot,
                        const game::mini_room::MultiYutLeaveNotice notice) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgLeaveAck);
  packet.Encode4(kept_slot);
  packet.Encode1(std::to_underlying(notice));
  return packet;
}

OutPacket MultiYutYourTurn(const uint32_t character_id) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgYourTurnAck);
  packet.Encode4(character_id);
  return packet;
}

OutPacket MultiYutSelectedPiece(
    const game::mini_room::MultiYutState state,
    const std::span<const game::mini_room::MultiYutTarget> targets) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kMygSelectPieceAck);
  packet.Encode1(std::to_underlying(state));
  packet.Encode1(static_cast<uint8_t>(targets.size()));
  for (const game::mini_room::MultiYutTarget& target : targets) {
    EncodeYutThrow(packet, target.thrown);
    packet.Encode1(target.node);
  }
  return packet;
}

OutPacket MultiYutChosePosition(
    const MultiYutChosenMove& move, const int32_t seconds,
    const std::span<const game::mini_room::YutThrow> held) {
  OutPacket packet =
      MultiYutChosePositionHead(MiniRoomAction::kMygChoosePositionAck, move);
  if (move.caught != game::mini_room::kYutNoPiece) {
    packet.Encode4(static_cast<uint32_t>(seconds));
  }
  packet.Encode1(move.joined);
  EncodeYutHeld(packet, held);
  return packet;
}

OutPacket MultiYutOppChosePosition(
    const MultiYutChosenMove& move,
    const std::span<const game::mini_room::YutThrow> held) {
  OutPacket packet =
      MultiYutChosePositionHead(MiniRoomAction::kMygOppChoosePositionAck, move);
  packet.Encode1(move.joined);
  EncodeYutHeld(packet, held);
  return packet;
}

OutPacket MultiYutFinishMovePiece(const game::mini_room::MultiYutState state) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kMygFinishMovePieceAck);
  packet.Encode1(std::to_underlying(state));
  return packet;
}

OutPacket MultiYutReSelect(const game::mini_room::MultiYutState state) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kMygReSelectAck);
  packet.Encode1(std::to_underlying(state));
  return packet;
}

namespace {

using TenthAnniAtPosKind = game::mini_room::TenthAnniAtPos;
using game::mini_room::TenthAnniCard;
using game::mini_room::TenthAnniHpBlock;

// OnAtPos 0xD91210 reads at most 30 cells or up to this end byte
constexpr uint8_t kTenthAnniCellListEnd = 0xFF;

void EncodeTenthAnniHp(OutPacket& packet, const TenthAnniHpBlock& hp) {
  for (const game::mini_room::TenthAnniHp& slot : hp) {
    packet.Encode2(static_cast<uint16_t>(slot.delta));
    packet.Encode2(slot.hp);
    packet.Encode2(slot.total);
  }
}

OutPacket TenthAnniAtPosCardHead(const uint8_t slot, const TenthAnniCard card) {
  OutPacket packet = TenthAnniAtPos(slot, TenthAnniAtPosKind::kSpecialCard);
  packet.Encode1(std::to_underlying(card));
  return packet;
}

}  // namespace

OutPacket TenthAnniUserStart(
    const std::span<const game::mini_room::TenthAnniSlotStart,
                    game::mini_room::kTenthAnniSeats>
        slots,
    const uint8_t turn) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgInitAck);
  for (const game::mini_room::TenthAnniSlotStart& slot : slots) {
    packet.Encode1(std::to_underlying(slot.state));
    packet.Encode2(slot.hp);
    packet.Encode1(slot.slot);
    packet.Encode4(slot.character_id);
  }
  packet.Encode1(turn);
  return packet;
}

OutPacket TenthAnniDice(const uint8_t dice1, const uint8_t dice2,
                        const uint8_t turn, const uint8_t from,
                        const uint8_t to) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgDiceAck);
  packet.Encode1(dice1);
  packet.Encode1(dice2);
  packet.Encode1(turn);
  packet.Encode1(from);
  packet.Encode1(to);
  return packet;
}

OutPacket TenthAnniResultAck(const game::mini_room::TenthAnniResult result) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kBgResultAck);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket TenthAnniAtPos(const uint8_t slot, const TenthAnniAtPosKind kind) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgAtPosAck);
  packet.Encode4(slot);
  packet.Encode1(std::to_underlying(kind));
  return packet;
}

OutPacket TenthAnniAtPosPrompt(const uint8_t slot,
                               const TenthAnniAtPosKind kind,
                               const uint16_t value) {
  OutPacket packet = TenthAnniAtPos(slot, kind);
  packet.Encode2(value);
  return packet;
}

OutPacket TenthAnniAtPosState(const uint8_t slot, const TenthAnniAtPosKind kind,
                              const game::mini_room::TenthAnniState state) {
  OutPacket packet = TenthAnniAtPos(slot, kind);
  packet.Encode1(std::to_underlying(state));
  return packet;
}

OutPacket TenthAnniAtPosCard(const uint8_t slot, const TenthAnniCard card) {
  return TenthAnniAtPosCardHead(slot, card);
}

OutPacket TenthAnniAtPosShield(const uint8_t slot, const uint8_t shield_slot) {
  OutPacket packet = TenthAnniAtPosCardHead(slot, TenthAnniCard::kDefence);
  packet.Encode1(shield_slot);
  return packet;
}

OutPacket TenthAnniAtPosMove(const uint8_t slot,
                             const game::mini_room::TenthAnniState state) {
  OutPacket packet = TenthAnniAtPosCardHead(slot, TenthAnniCard::kMove);
  packet.Encode1(std::to_underlying(state));
  return packet;
}

OutPacket TenthAnniAtPosCells(const uint8_t slot, const TenthAnniCard card,
                              const std::span<const uint8_t> cells) {
  OutPacket packet = TenthAnniAtPosCardHead(slot, card);
  const std::span<const uint8_t> sent = cells.first(
      std::min<size_t>(cells.size(), game::mini_room::kTenthAnniCells));
  for (const uint8_t cell : sent) {
    packet.Encode1(cell);
  }
  if (sent.size() < game::mini_room::kTenthAnniCells) {
    packet.Encode1(kTenthAnniCellListEnd);
  }
  return packet;
}

OutPacket TenthAnniTame(const game::mini_room::TenthAnniTameFlag flag,
                        const uint8_t owner, const uint8_t cell,
                        const uint8_t reinforce, const uint32_t other,
                        const TenthAnniHpBlock& hp) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgTameAck);
  packet.Encode1(std::to_underlying(flag));
  packet.Encode1(owner);
  packet.Encode1(cell);
  packet.Encode1(reinforce);
  packet.Encode4(other);
  EncodeTenthAnniHp(packet, hp);
  return packet;
}

OutPacket TenthAnniChangedState(
    const std::span<const game::mini_room::TenthAnniState,
                    game::mini_room::kTenthAnniSeats>
        states,
    const uint8_t turn) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgChangedStateAck);
  for (const game::mini_room::TenthAnniState state : states) {
    packet.Encode1(std::to_underlying(state));
  }
  packet.Encode1(turn);
  return packet;
}

OutPacket TenthAnniChangedHp(const TenthAnniHpBlock& hp) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgChangedHpAck);
  EncodeTenthAnniHp(packet, hp);
  return packet;
}

OutPacket TenthAnniSelectCellMove(const uint8_t from, const uint8_t to) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgSelectCellAck);
  packet.Encode1(std::to_underlying(TenthAnniCard::kMove));
  packet.Encode1(from);
  packet.Encode1(to);
  return packet;
}

OutPacket TenthAnniSelectCellPrompt(const TenthAnniCard kind,
                                    const uint16_t value, const uint8_t cell) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgSelectCellAck);
  packet.Encode1(std::to_underlying(kind));
  packet.Encode2(value);
  packet.Encode1(cell);
  return packet;
}

OutPacket TenthAnniDie(const uint8_t slot, const TenthAnniHpBlock& hp) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgDieAck);
  packet.Encode1(slot);
  EncodeTenthAnniHp(packet, hp);
  return packet;
}

OutPacket TenthAnniDestroyedShield(const uint8_t slot) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgDestroyedShieldAck);
  packet.Encode1(slot);
  return packet;
}

OutPacket TenthAnniEffect(const TenthAnniCard card, const int32_t slot) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgEffectAck);
  packet.Encode1(std::to_underlying(card));
  packet.Encode4(static_cast<uint32_t>(slot));
  return packet;
}

OutPacket TenthAnniHpSync(const TenthAnniHpBlock& hp) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgHpSyncAck);
  EncodeTenthAnniHp(packet, hp);
  return packet;
}

OutPacket TenthAnniSpecialEffect(
    const game::mini_room::TenthAnniSpecialEffect type, const bool show,
    const std::span<const uint8_t> cells) {
  OutPacket packet = mini_room::Action(MiniRoomAction::kTabgSpecialEffect);
  packet.Encode4(std::to_underlying(type));
  packet.Encode4(show ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(cells.size()));
  for (const uint8_t cell : cells) {
    packet.Encode4(cell);
  }
  return packet;
}

}  // namespace lonems::net::packets::board_game
