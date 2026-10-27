#include "server/channel/channel_server.h"

#include <asio/post.hpp>
#include <cstddef>
#include <format>
#include <future>
#include <memory>
#include <utility>
#include <variant>

#include "db/database.h"
#include "game/character/job.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/key_mapped_packet.h"
#include "net/packets/wvs_context_packet.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/server_config.h"
#include "user/character_save.h"
#include "user/user.h"
#include "util/log.h"
#include "world/channel.h"

namespace lonems::server {

namespace {

void SendKeyMappedInit(const user::User& user) {
  const user::KeyMappedData& keys = user.key_mapped();
  const user::FuncKeyMappedMan& func_keys = keys.func_key_mapped_man;
  net::ClientSocket& socket = user.socket();
  socket.SendPacket(net::packets::key_mapped::FuncKeyMappedInit(
      func_keys, game::character::IsBeastTamerJob(
                     user.character_data().character_stat().job)));
  socket.SendPacket(net::packets::key_mapped::PetConsumeItemInit(
      func_keys.pet_consume_item_id));
  socket.SendPacket(net::packets::key_mapped::PetConsumeMpItemInit(
      func_keys.pet_consume_mp_item_id));
  socket.SendPacket(net::packets::key_mapped::PetConsumeAllCureItemInit(
      func_keys.pet_consume_all_cure_item_id));
  socket.SendPacket(net::packets::key_mapped::QuickslotMappedInit(
      keys.quickslot_key_mapped_man));
  socket.SendPacket(
      net::packets::key_mapped::MacroSysDataInit(keys.macro_sys_data));
}

}  // namespace

ChannelServer::ChannelServer(
    net::IoContextPool& network_pool, net::IoContextPool& game_pool,
    const world::Channel& channel, AccountSessions& sessions,
    MigrationRegistry& migrations, db::Database& database,
    std::shared_ptr<const script::ScriptSnapshot> scripts)
    : channel_(channel),
      game_context_(game_pool.Next()),
      sessions_(sessions),
      migrations_(migrations),
      database_(database),
      field_manager_(game_context_, channel.channel_id(), std::move(scripts)),
      tcp_server_(std::format("ChannelServer {}", channel.name()), network_pool,
                  game_context_, channel.port(), *this,
                  net::SocketOptions{.idle_timeout = kIdleTimeout,
                                     .alive_interval = kAliveInterval,
                                     .log_packets = kLogPackets}) {}

void ChannelServer::Start() {
  if (channel_.world_id() == kWorlds.front() && channel_.channel_id() == 0) {
    net::PacketHandlerRegistry<ChannelServer>::Instance().LogRegistrations(
        "ChannelServer");
  }
  tcp_server_.Start();
  asio::post(game_context_, [this] { field_manager_.Start(); });
}

void ChannelServer::Shutdown() {
  std::promise<void> done;
  asio::post(game_context_, [this, &done] {
    users_.ForEach([this](user::User& user) {
      LeaveGame(user);
      user.socket().Close();
    });
    field_manager_.Stop();
    done.set_value();
  });
  done.get_future().wait();
}

MigrationTarget ChannelServer::migration_target() const {
  return MigrationTarget{.world_id = channel_.world_id(),
                         .channel_id = channel_.channel_id(),
                         .cash_shop = false};
}

void ChannelServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void ChannelServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

user::User& ChannelServer::AttachUser(net::ClientSocket& socket,
                                      std::shared_ptr<user::User> user) {
  const size_t attached_before = users_.size();
  user::User& attached = users_.Attach(socket, std::move(user));
  if (users_.size() > attached_before) {
    channel_.AddUser();
  }
  return attached;
}

void ChannelServer::EnterGame(const std::shared_ptr<net::ClientSocket>& socket,
                              MigrationTicket ticket) {
  auto* load = std::get_if<CharacterLoad>(&ticket.load);
  if (load == nullptr || socket->context<user::User>() != nullptr) {
    util::LogError("[{}] Character {} could not be loaded.", name(),
                   ticket.character_id);
    socket->Close();
    migrations_.Abandon(std::move(ticket));
    return;
  }
  const bool carries_unsaved = ticket.carries_unsaved;
  auto user = std::make_shared<user::User>(
      socket, ticket.session, std::move(load->account),
      std::move(load->character), load->key_mapped);
  user::User& entered = AttachUser(*socket, std::move(user));
  if (carries_unsaved) {
    entered.MarkDirty();
  }
  sessions_.Move(entered.account_id(), entered.session(),
                 AccountLocation::kChannel);

  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  const game::character::CharacterStat& stat =
      entered.character_data().character_stat();
  game::field::Field* field =
      field_manager_.Resolve(static_cast<int32_t>(stat.pos_map), now);
  if (field == nullptr) {
    util::LogError("[{}] No field for character {}.", name(),
                   entered.character_id());
    socket->Close();
    return;
  }
  field->AddUser(entered,
                 game::field::TransferTarget{.field_id = field->field_id(),
                                             .portal = stat.portal,
                                             .spawn_position = std::nullopt,
                                             .revive = false,
                                             .white_fade_in_out = false,
                                             .overlap_screen = false},
                 now);
  SendKeyMappedInit(entered);
  socket->SendPacket(net::packets::wvs_context::EventNameTag(
      entered.character_data().records()));
  util::LogInfo("[{}] Character {} entered field {}.", name(),
                entered.character_id(), field->field_id());
}

void ChannelServer::LeaveGame(user::User& user) {
  if (user.state() == user::UserState::kMigrated ||
      user.state() == user::UserState::kDetached) {
    return;
  }
  if (game::field::Field* field = user.field(); field != nullptr) {
    field->RemoveUser(user, game::field::FieldClock::now());
  }
  if (user.dirty()) {
    const uint64_t save_seq = user.mutable_character_data().TakeSaveSeq();
    user::SaveCharacter(database_, user::CharacterSnapshot{
                                       .character = user.ReleaseCharacterData(),
                                       .key_mapped = user.key_mapped(),
                                       .save_seq = save_seq});
  }
  sessions_.Release(user.account_id(), user.session());
  user.set_state(user::UserState::kDetached);
}

void ChannelServer::OnClose(net::ClientSocket& socket) {
  if (const std::shared_ptr<user::User> user = users_.Detach(socket)) {
    LeaveGame(*user);
    channel_.RemoveUser();
  }
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server
