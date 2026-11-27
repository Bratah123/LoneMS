#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/linked_skill_repository.h"
#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/quest/quest_demand.h"
#include "game/skill/skill_level.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "server/channel/channel_server.h"
#include "user/character_save.h"
#include "user/combat/user_skills.h"
#include "user/migration/user_save.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/quest_info.h"

namespace lonems::server {

namespace {

using game::skill::SetSonOfLinkedSkillResult;

constexpr auto kChangeLinkTargetQuest =
    static_cast<uint16_t>(game::skill::kChangeLinkTargetQuestId);
// Never a MariaDB code: rolls a stale link save back without a retry
constexpr uint32_t kErrorStaleLinkSave = 101;

struct LinkOutcome {
  SetSonOfLinkedSkillResult result = SetSonOfLinkedSkillResult::kFailUnknown;
  std::string target_name;
  std::string owner_name;
};

// The target must be another character of the same account and world
db::Result<LinkOutcome> WriteLink(db::Connection& connection,
                                  const db::LinkedSkill& link,
                                  const uint32_t account_id,
                                  const uint8_t world_id,
                                  const user::CharacterSnapshot& snapshot) {
  const db::CharacterRows rows = user::ToRows(snapshot);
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
    auto saved = db::SaveCharacter(connection, rows);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      return std::unexpected(db::DbError{.code = kErrorStaleLinkSave,
                                         .message = "stale character save"});
    }
    if (db::Status status = db::SetLinkedSkill(connection, link); !status) {
      return std::unexpected(std::move(status.error()));
    }
    return outcome;
  });
}

// The link closes quest 7783's daily gate, so the button greys out until then
void CompleteChangeLinkTarget(user::User& user, const wz::QuestTemplate& quest,
                              const int64_t now) {
  const user::QuestRequest request{
      .npc_template_id = quest.start_demand().npc(),
      .force = true,
      .show_complete_effect = false};
  if (user.quests().StartQuest(quest, request, now).result !=
          user::QuestActResult::kDone ||
      user.quests().CompleteQuest(quest, request, now).result !=
          user::QuestActResult::kDone) {
    user.mutable_character_data().SetQuestComplete(kChangeLinkTargetQuest, now);
    util::LogWarn("[Link] {} quest {} was not completed", user.character_id(),
                  quest.quest_id());
  }
}

void RevertChangeLinkTarget(user::User& user,
                            const std::optional<int64_t> prev_completed_at) {
  if (prev_completed_at) {
    user.mutable_character_data().SetQuestComplete(kChangeLinkTargetQuest,
                                                   *prev_completed_at);
  } else {
    user.mutable_character_data().RemoveQuestComplete(kChangeLinkTargetQuest);
  }
  user.MarkDirty();
}

void FinishLink(user::User& user, const db::LinkedSkill& link,
                const int64_t now,
                const std::optional<int64_t> prev_completed_at,
                const db::Result<LinkOutcome>& outcome) {
  if (!outcome) {
    RevertChangeLinkTarget(user, prev_completed_at);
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
      if (const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(
              game::skill::kChangeLinkTargetQuestId);
          quest != nullptr) {
        CompleteChangeLinkTarget(user, *quest, now);
      }
      util::LogInfo("[Link] {} linked {} to {}", user.character_id(),
                    link.original_skill_id, link.target_character_id);
      user.socket().SendPacket(
          net::packets::wvs_context::SetSonOfLinkedSkillSuccess(
              link.original_skill_id, link.target_character_id,
              outcome->target_name));
      return;
    case SetSonOfLinkedSkillResult::kFailParentAlreadyExist:
      RevertChangeLinkTarget(user, prev_completed_at);
      user.socket().SendPacket(
          net::packets::wvs_context::SetSonOfLinkedSkillParentAlreadyExist(
              link.original_skill_id, outcome->target_name,
              outcome->owner_name));
      return;
    default:
      RevertChangeLinkTarget(user, prev_completed_at);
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
  const int64_t now = util::NowUnixMillis();
  const wz::QuestTemplate* quest =
      wz::QuestInfo::Get().GetQuest(game::skill::kChangeLinkTargetQuestId);
  if (quest == nullptr ||
      !game::quest::CheckStartDemand(
          *quest,
          {.character = character,
           .npc_template_id = quest->start_demand().npc(),
           .field_id =
               client.field() != nullptr ? client.field()->field_id() : 0,
           .now = now,
           .temporary_stats = &client.buffs().temporary_stats()})) {
    refuse("the daily link was used");
    return;
  }
  const auto completes = character.quest_complete();
  const auto prev =
      std::ranges::find(completes, kChangeLinkTargetQuest,
                        &game::character::QuestComplete::quest_id);
  const std::optional<int64_t> prev_completed_at =
      prev != completes.end() ? std::optional<int64_t>(prev->completed_at)
                              : std::nullopt;
  const uint32_t account_id = client.account_id();
  const uint8_t world_id = character.world_id();
  const db::LinkedSkill link{.owner_character_id = client.character_id(),
                             .target_character_id = request.target_character_id,
                             .original_skill_id = request.original_skill_id};
  client.mutable_character_data().SetQuestComplete(kChangeLinkTargetQuest, now);
  user::CharacterSnapshot snapshot =
      client.save().SnapshotCharacterData(std::chrono::steady_clock::now());
  client.skills().set_link_skill_request_pending(true);
  server.database().Run(
      client.character_id(), server.game_context().get_executor(),
      [link, account_id, world_id,
       snapshot = std::move(snapshot)](db::Connection& connection) {
        return WriteLink(connection, link, account_id, world_id, snapshot);
      },
      [&server, weak = client.weak_from_this(), link, now,
       prev_completed_at](db::Result<LinkOutcome> outcome) {
        net::RunForClient(server.name(), weak, [&](user::User& user) {
          user.skills().set_link_skill_request_pending(false);
          if (user.state() != user::UserState::kInField) {
            return;
          }
          FinishLink(user, link, now, prev_completed_at, outcome);
        });
      });
}

}  // namespace lonems::server
