#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"
#include "game/character/character_card.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/login/login_client.h"
#include "server/login/login_server.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::character::CharacterCardDeckError;
using DeckResult = db::Result<std::optional<CharacterCardDeckError>>;

DeckResult StoreCharacterCardDeck(
    db::Connection& connection, const uint32_t account_id,
    const uint8_t world_id,
    const game::character::UpdateCharacterCardRequest& request) {
  return connection.Transaction([&] -> DeckResult {
    auto rows =
        db::LoadCharacterCardCandidates(connection, account_id, world_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    std::vector<game::character::CharacterCardCandidate> candidates;
    candidates.reserve(rows->size());
    for (const db::CharacterCardCandidateRow& row : *rows) {
      candidates.push_back(
          {.character_id = row.id, .level = row.level, .job = row.job});
    }
    const auto deck = game::character::MakeCharacterCardDeck(
        request.character_ids, candidates);
    if (!deck) {
      return std::optional<CharacterCardDeckError>(deck.error());
    }
    if (auto status = db::ReplaceCharacterCardDeck(
            connection, account_id, world_id, request.character_ids);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return std::nullopt;
  });
}

}  // namespace

// CUICharacterCard::SaveDeck 0xE26810 expects no reply
LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUpdateCharacterCard) {
  game::character::UpdateCharacterCardRequest request;
  request.Decode(packet);
  const auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (packet.failed() || packet.remaining() != 0 || accepted == nullptr ||
      !accepted->select_world) {
    util::LogWarn(
        "[LoginServer] Character card update dropped: malformed or no world "
        "selected");
    return;
  }
  const uint32_t account_id = accepted->account.id();
  const auto world_id = static_cast<uint8_t>(accepted->select_world->world_id);
  if (!client.TryUpdateCharacterCard(std::chrono::steady_clock::now())) {
    util::LogWarn(
        "[LoginServer] Account {} character card update refused: sent again "
        "within the SaveDeck interval",
        account_id);
    return;
  }
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [account_id, world_id, request](db::Connection& connection) {
        return StoreCharacterCardDeck(connection, account_id, world_id,
                                      request);
      },
      [account_id, world_id](const DeckResult result) {
        if (!result) {
          util::LogError(
              "[LoginServer] Account {} world {} character card update "
              "failed: {} ({})",
              account_id, world_id, result.error().message,
              result.error().code);
          return;
        }
        if (result->has_value()) {
          util::LogWarn(
              "[LoginServer] Account {} world {} character card update "
              "refused: {}",
              account_id, world_id,
              game::character::CharacterCardDeckErrorName(**result));
          return;
        }
        util::LogInfo(
            "[LoginServer] Account {} world {} character card deck saved",
            account_id, world_id);
      });
}

}  // namespace lonems::server
