#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <random>
#include <string_view>
#include <utility>
#include <variant>

#include "db/character_repository.h"
#include "db/connection.h"
#include "game/alba/alba.h"
#include "game/constants/character/alba_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/login/login_packet.h"
#include "server/login/login_client.h"
#include "server/login/login_server.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::server {

namespace {

constexpr std::string_view kAlbaServerName = "LoginServer";

struct AlbaWorkOutcome {
  net::packets::login::AlbaResultCode code =
      net::packets::login::AlbaResultCode::kRequestFailed;
  game::alba::AlbaState state;
  std::string_view refusal_reason;
  bool idempotent = false;
};

AlbaWorkOutcome AlbaRefusalOutcome(
    const net::packets::login::AlbaResultCode code,
    const std::string_view reason) {
  return {
      .code = code, .state = {}, .refusal_reason = reason, .idempotent = false};
}

AlbaWorkOutcome AlbaSuccessOutcome(const game::alba::AlbaState& state,
                                   const bool idempotent = false) {
  return {.code = net::packets::login::AlbaResultCode::kSuccess,
          .state = state,
          .refusal_reason = {},
          .idempotent = idempotent};
}

void SendAlbaRefusal(LoginClient& client, const uint32_t character_id) {
  client.socket().SendPacket(net::packets::login::AlbaResult(
      character_id, net::packets::login::AlbaResultCode::kRequestFailed));
}

game::alba::AlbaState AlbaStateFromRow(const db::AlbaRow& row) {
  return {.activity_id = row.alba_activity_id,
          .start_time = row.alba_start_time,
          .duration = row.alba_duration,
          .special_reward = row.alba_special_reward != 0};
}

int32_t NextAlbaSpecialRoll() {
  thread_local std::mt19937_64 generator([] {
    std::random_device device;
    return (static_cast<uint64_t>(device()) << 32U) |
           static_cast<uint64_t>(device());
  }());
  std::uniform_int_distribution<int32_t> distribution(
      0, game::constants::kAlbaSpecialChanceDenom - 1);
  return distribution(generator);
}

db::Result<AlbaWorkOutcome> StartAlbaTransaction(db::Connection& connection,
                                                 const uint32_t character_id,
                                                 const db::CharacterOwner owner,
                                                 const uint8_t activity_id,
                                                 const int64_t now) {
  return connection.Transaction([&] -> db::Result<AlbaWorkOutcome> {
    auto row = db::LoadAlbaRowForUpdate(connection, character_id);
    if (!row) {
      return std::unexpected(std::move(row.error()));
    }
    if (!row->has_value() || row->value().account_id != owner.account_id ||
        row->value().world_id != owner.world_id) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kRequestFailed,
          "character missing or owner mismatch");
    }
    if (row->value().reserved_delete_at != 0) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kReservedDelete,
          "awaiting deletion");
    }
    if (row->value().level < game::constants::kAlbaMinLevel) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kRequestFailed,
          "level below minimum");
    }
    const game::alba::AlbaState current = AlbaStateFromRow(row->value());
    const game::alba::AlbaPhase phase = game::alba::GetAlbaPhase(current);
    if (phase == game::alba::AlbaPhase::kCompleted) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kJustFinished,
          "reward unclaimed");
    }
    if (phase == game::alba::AlbaPhase::kWorking) {
      if (current.activity_id == activity_id) {
        return AlbaSuccessOutcome(current, true);
      }
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kRequestFailed,
          "already working another activity");
    }
    auto working = db::CountWorkingAlba(connection, owner, character_id);
    if (!working) {
      return std::unexpected(std::move(working.error()));
    }
    if (std::cmp_greater_equal(*working,
                               game::constants::kAlbaMaxWorkingPerWorld)) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kRequestFailed,
          "working character cap reached");
    }
    const game::alba::AlbaState started{.activity_id = activity_id,
                                        .start_time = now,
                                        .duration = 0,
                                        .special_reward = false};
    if (auto status = db::UpdateAlba(connection, character_id,
                                     started.activity_id, started.start_time,
                                     started.duration, started.special_reward);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return AlbaSuccessOutcome(started);
  });
}

db::Result<AlbaWorkOutcome> FinishAlbaTransaction(
    db::Connection& connection, const uint32_t character_id,
    const db::CharacterOwner owner, const int64_t now,
    const int32_t special_roll, const game::alba::AlbaRewardTable& rewards) {
  return connection.Transaction([&] -> db::Result<AlbaWorkOutcome> {
    auto row = db::LoadAlbaRowForUpdate(connection, character_id);
    if (!row) {
      return std::unexpected(std::move(row.error()));
    }
    if (!row->has_value() || row->value().account_id != owner.account_id ||
        row->value().world_id != owner.world_id) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kRequestFailed,
          "character missing or owner mismatch");
    }
    if (row->value().reserved_delete_at != 0) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kReservedDelete,
          "awaiting deletion");
    }
    const game::alba::AlbaState current = AlbaStateFromRow(row->value());
    const game::alba::AlbaPhase phase = game::alba::GetAlbaPhase(current);
    if (phase == game::alba::AlbaPhase::kIdle) {
      return AlbaRefusalOutcome(
          net::packets::login::AlbaResultCode::kRequestFailed,
          "character is idle");
    }
    if (phase == game::alba::AlbaPhase::kCompleted) {
      return AlbaSuccessOutcome(current, true);
    }
    const int32_t hours = game::alba::AlbaWorkedHours(current.start_time, now);
    if (hours == 0) {
      const game::alba::AlbaState cleared{};
      if (auto status =
              db::UpdateAlba(connection, character_id, 0, 0, 0, false);
          !status) {
        return std::unexpected(std::move(status.error()));
      }
      return AlbaSuccessOutcome(cleared);
    }
    const bool special = game::alba::RollAlbaSpecialReward(
        rewards, current.activity_id, hours, special_roll);
    const game::alba::AlbaState completed{.activity_id = current.activity_id,
                                          .start_time = current.start_time,
                                          .duration = hours,
                                          .special_reward = special};
    if (auto status = db::UpdateAlba(
            connection, character_id, completed.activity_id,
            completed.start_time, completed.duration, completed.special_reward);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return AlbaSuccessOutcome(completed);
  });
}

void OnAlbaRequestDone(LoginClient& client, const db::CharacterOwner owner,
                       const uint32_t character_id, const bool is_start,
                       const db::Result<AlbaWorkOutcome>& outcome) {
  client.EndRequest(LoginRequest::kAlbaRequest);
  if (!outcome) {
    util::LogError(
        "[Alba] Account {} world {} character {} {} failed: {} ({}).",
        owner.account_id, owner.world_id, character_id,
        is_start ? "start" : "finish", outcome.error().message,
        outcome.error().code);
    client.socket().SendPacket(net::packets::login::AlbaResult(
        character_id, net::packets::login::AlbaResultCode::kSystemError));
    return;
  }
  if (outcome->code != net::packets::login::AlbaResultCode::kSuccess) {
    util::LogWarn("[Alba] Account {} world {} character {} {} refused ({}).",
                  owner.account_id, owner.world_id, character_id,
                  is_start ? "start" : "finish", outcome->refusal_reason);
    client.socket().SendPacket(
        net::packets::login::AlbaResult(character_id, outcome->code));
    return;
  }
  if (is_start) {
    util::LogInfo("[Alba] Account {} world {} character {} started {}{}.",
                  owner.account_id, owner.world_id, character_id,
                  game::alba::AlbaActivityName(outcome->state.activity_id),
                  outcome->idempotent ? " (retry)" : "");
  } else if (outcome->state.activity_id == 0) {
    util::LogInfo(
        "[Alba] Account {} world {} character {} cancelled (under 1h).",
        owner.account_id, owner.world_id, character_id);
  } else {
    util::LogInfo(
        "[Alba] Account {} world {} character {} finished {} ({}h, "
        "special={}){}.",
        owner.account_id, owner.world_id, character_id,
        game::alba::AlbaActivityName(outcome->state.activity_id),
        outcome->state.duration, outcome->state.special_reward,
        outcome->idempotent ? " (retry)" : "");
  }
  client.socket().SendPacket(net::packets::login::AlbaResult(
      character_id, outcome->code, outcome->state));
}

}  // namespace

// CUIAlba::SendAlbaRequest 0xDBC940 is exclusive, so every path sends LP 30
LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kAlbaRequest) {
  net::packets::login::AlbaRequest request;
  request.Decode(packet);
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn(
        "[Alba] {} sent a malformed AlbaRequest (failed={}, remaining={}).",
        client.socket().address(), packet.failed(), packet.remaining());
    SendAlbaRefusal(client, request.character_id);
    return;
  }
  const auto* accepted = std::get_if<LoginPinAccepted>(&client.state());
  if (accepted == nullptr || !accepted->select_world) {
    util::LogWarn("[Alba] {} sent AlbaRequest outside world selection.",
                  client.socket().address());
    SendAlbaRefusal(client, request.character_id);
    return;
  }
  const db::CharacterOwner owner{
      .account_id = accepted->account.id(),
      .world_id = std::to_underlying(accepted->select_world->world_id)};
  if (client.request_pending()) {
    util::LogWarn(
        "[Alba] Account {} world {} sent AlbaRequest while another request "
        "was pending.",
        owner.account_id, owner.world_id);
    SendAlbaRefusal(client, request.character_id);
    return;
  }
  const bool is_start =
      request.type ==
      std::to_underlying(net::packets::login::AlbaRequestType::kSelectActivity);
  const bool is_finish =
      request.type ==
      std::to_underlying(net::packets::login::AlbaRequestType::kReward);
  if (!is_start && !is_finish) {
    util::LogWarn(
        "[Alba] Account {} world {} sent invalid AlbaRequest type {}.",
        owner.account_id, owner.world_id, request.type);
    SendAlbaRefusal(client, request.character_id);
    return;
  }
  if (request.character_id == 0) {
    util::LogWarn("[Alba] Account {} world {} sent AlbaRequest with id 0.",
                  owner.account_id, owner.world_id);
    SendAlbaRefusal(client, 0);
    return;
  }
  if (is_start && !game::alba::IsValidAlbaActivity(request.activity_id)) {
    util::LogWarn(
        "[Alba] Account {} world {} sent invalid activity {} for character {}.",
        owner.account_id, owner.world_id, request.activity_id,
        request.character_id);
    SendAlbaRefusal(client, request.character_id);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const uint32_t character_id = request.character_id;
  client.BeginRequest(LoginRequest::kAlbaRequest);
  if (is_start) {
    auto work = [character_id, owner, activity_id = request.activity_id,
                 now](db::Connection& connection) {
      return StartAlbaTransaction(connection, character_id, owner, activity_id,
                                  now);
    };
    server.database().Run(
        character_id, server.game_context().get_executor(), std::move(work),
        [weak = client.weak_from_this(), owner,
         character_id](const db::Result<AlbaWorkOutcome>& outcome) {
          net::RunForClient(kAlbaServerName, weak, [&](LoginClient& locked) {
            OnAlbaRequestDone(locked, owner, character_id, true, outcome);
          });
        });
    return;
  }
  const int32_t special_roll = NextAlbaSpecialRoll();
  std::shared_ptr<const game::alba::AlbaRewardTable> rewards =
      server.alba_rewards();
  auto work = [character_id, owner, now, special_roll,
               rewards = std::move(rewards)](db::Connection& connection) {
    return FinishAlbaTransaction(connection, character_id, owner, now,
                                 special_roll, *rewards);
  };
  server.database().Run(
      character_id, server.game_context().get_executor(), std::move(work),
      [weak = client.weak_from_this(), owner,
       character_id](const db::Result<AlbaWorkOutcome>& outcome) {
        net::RunForClient(kAlbaServerName, weak, [&](LoginClient& locked) {
          OnAlbaRequestDone(locked, owner, character_id, false, outcome);
        });
      });
}

}  // namespace lonems::server
