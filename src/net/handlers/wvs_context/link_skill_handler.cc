#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "db/connection.h"
#include "db/database.h"
#include "db/linked_skill_repository.h"
#include "game/character/character_data.h"
#include "game/skill/skill_level.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::skill::SetSonOfLinkedSkillResult;

struct LinkOutcome {
  SetSonOfLinkedSkillResult result = SetSonOfLinkedSkillResult::kFailUnknown;
  std::string target_name;
  std::string owner_name;
};

// The target must be another character of the same account and world
db::Result<LinkOutcome> WriteLink(db::Connection& connection,
                                  const db::LinkedSkill& link,
                                  const uint32_t account_id,
                                  const uint8_t world_id) {
  return connection.Transaction([&] -> db::Result<LinkOutcome> {
    db::Result<std::optional<db::LinkTarget>> found =
        db::FindLinkTarget(connection, link.target_character_id);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!found->has_value()) {
      return LinkOutcome{};
    }
    const db::LinkTarget& target = **found;
    if (target.account_id != account_id || target.world_id != world_id ||
        !game::skill::IsLinkTargetAllowed(
            target.job, target.sub_job,
            game::skill::GetDuplicateOfOriginalSkill(link.original_skill_id))) {
      return LinkOutcome{};
    }
    LinkOutcome outcome{.result = SetSonOfLinkedSkillResult::kSuccess,
                        .target_name = std::string(target.name.view()),
                        .owner_name = {}};
    db::Result<std::optional<db::LinkedSkillOwner>> owner =
        db::FindLinkedSkillOwner(connection, link.target_character_id,
                                 link.original_skill_id);
    if (!owner) {
      return std::unexpected(std::move(owner.error()));
    }
    if (const std::optional<db::LinkedSkillOwner>& other = *owner;
        other.has_value() && other->id != link.owner_character_id) {
      outcome.result = SetSonOfLinkedSkillResult::kFailParentAlreadyExist;
      outcome.owner_name = std::string(other->name.view());
      return outcome;
    }
    if (db::Status status = db::SetLinkedSkill(connection, link); !status) {
      return std::unexpected(std::move(status.error()));
    }
    return outcome;
  });
}

void FinishLink(user::User& user, const db::LinkedSkill& link,
                const db::Result<LinkOutcome>& outcome) {
  if (!outcome) {
    util::LogError("[Link] {} linking {} to {} failed: {}", user.character_id(),
                   link.original_skill_id, link.target_character_id,
                   outcome.error().message);
    user.socket().SendPacket(
        net::packets::wvs_context::SetSonOfLinkedSkillFailed(
            SetSonOfLinkedSkillResult::kFailDbRequestFail,
            link.original_skill_id));
    return;
  }
  switch (outcome->result) {
    case SetSonOfLinkedSkillResult::kSuccess:
      util::LogInfo("[Link] {} linked {} to {}", user.character_id(),
                    link.original_skill_id, link.target_character_id);
      user.socket().SendPacket(
          net::packets::wvs_context::SetSonOfLinkedSkillSuccess(
              link.original_skill_id, link.target_character_id,
              outcome->target_name));
      return;
    case SetSonOfLinkedSkillResult::kFailParentAlreadyExist:
      user.socket().SendPacket(
          net::packets::wvs_context::SetSonOfLinkedSkillParentAlreadyExist(
              link.original_skill_id, outcome->target_name,
              outcome->owner_name));
      return;
    default:
      util::LogWarn("[Link] {} cannot link {} to {}", user.character_id(),
                    link.original_skill_id, link.target_character_id);
      user.socket().SendPacket(
          net::packets::wvs_context::SetSonOfLinkedSkillFailed(
              outcome->result, link.original_skill_id));
      return;
  }
}

}  // namespace

// CWvsContext::SendSetSonOfLinkedSkillRequest 0x16E9AD0 sets no exclusive flag
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kSetSonOfLinkedSkillRequest) {
  game::skill::SetSonOfLinkedSkillRequest request;
  request.Decode(packet);
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] Character {} sent a malformed CP 227", server.name(),
                  client.character_id());
    return;
  }
  if (client.skills().link_skill_request_pending()) {
    return;
  }
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[Link] {} linking {} to {} refused: {}",
                  client.character_id(), request.original_skill_id,
                  request.target_character_id, reason);
    client.socket().SendPacket(
        net::packets::wvs_context::SetSonOfLinkedSkillFailed(
            SetSonOfLinkedSkillResult::kFailUnknown,
            request.original_skill_id));
  };
  const game::character::CharacterData& character = client.character_data();
  const game::character::CharacterStat& stat = character.character_stat();
  const auto* original = character.GetSkillRecord(request.original_skill_id);
  if (request.original_skill_id <= 0 ||
      request.original_skill_id !=
          game::skill::GetLinkedRaceEffectSkillForJob(stat.job, stat.sub_job) ||
      original == nullptr) {
    refuse("not this job's original");
    return;
  }
  if (game::skill::GetSkillRecordValue(character, *original) <= 0) {
    refuse("link skill sharing is locked");
    return;
  }
  if (request.target_character_id == client.character_id()) {
    refuse("the target is the owner");
    return;
  }
  const uint32_t account_id = client.account_id();
  const uint8_t world_id = character.world_id();
  const db::LinkedSkill link{.owner_character_id = client.character_id(),
                             .target_character_id = request.target_character_id,
                             .original_skill_id = request.original_skill_id};
  client.skills().set_link_skill_request_pending(true);
  server.database().Run(
      client.character_id(), server.game_context().get_executor(),
      [link, account_id, world_id](db::Connection& connection) {
        return WriteLink(connection, link, account_id, world_id);
      },
      [&server, weak = client.weak_from_this(),
       link](db::Result<LinkOutcome> outcome) {
        net::RunForClient(server.name(), weak, [&](user::User& user) {
          user.skills().set_link_skill_request_pending(false);
          if (user.state() != user::UserState::kInField) {
            return;
          }
          FinishLink(user, link, outcome);
        });
      });
}

}  // namespace lonems::server
