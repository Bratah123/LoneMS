#include "server/channel/channel_server.h"

#include <algorithm>
#include <array>
#include <asio/error_code.hpp>
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "client/client_identity.h"
#include "command/command.h"
#include "db/database.h"
#include "db/pending_money_repository.h"
#include "game/alba/alba.h"
#include "game/commerce/commerce.h"
#include "game/constants/instance/dojang_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/evolving/evolving_entry.h"
#include "game/evolving/evolving_system.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/free_market/free_market.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/gachapon/gachapon.h"
#include "game/inventory/item_sn_allocator.h"
#include "game/job/job.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "game/reward_box/reward_box.h"
#include "game/shop/shop.h"
#include "game/skill/guild/guild_skill.h"
#include "game/star_planet/star_planet_data.h"
#include "game/stat/basic_stat.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/client_socket/client_socket_packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/key_mapped/key_mapped_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "net/packets/wvs_context/black_list_packet.h"
#include "net/packets/wvs_context/broadcast_packet.h"
#include "net/packets/wvs_context/dojang_packet.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "net/packets/wvs_context/tower_rank_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "net/tcp_server.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_library.h"
#include "server/alba_reward_library.h"
#include "server/channel/event_list.h"
#include "server/channel/mini_room/shop/entrusted_shop.h"
#include "server/channel/mini_room/shop/shop_scanner.h"
#include "server/channel/reward_box.h"
#include "server/channel/script_conversation.h"
#include "server/channel/squad.h"
#include "server/channel/star_planet_hub.h"
#include "server/channel/star_planet_matching.h"
#include "server/channel/star_planet_world_events.h"
#include "server/channel/wait_queue.h"
#include "server/chat/chat_server.h"
#include "server/client_table.h"
#include "server/field_data_library.h"
#include "server/gachapon_library.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/reward_library.h"
#include "server/script_reloader.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "server/shop_library.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/character_save.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_use.h"
#include "user/inventory/user_monster_book.h"
#include "user/inventory/user_trunk.h"
#include "user/migration/user_migration.h"
#include "user/migration/user_save.h"
#include "user/profession/user_profession.h"
#include "user/quest/user_quests.h"
#include "user/social/user_guild.h"
#include "user/social/user_mini_room.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/ascii.h"
#include "util/function_ref.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/dojang/dojang_ranking.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild.h"
#include "world/guild/guild_service.h"
#include "world/party/party.h"
#include "world/party/party_service.h"
#include "world/star_planet/star_planet_service.h"
#include "world/tower_rank/tower_rank.h"
#include "world/world.h"

namespace lonems::server {

namespace {

// KMST FIELDOPT_MIGRATELIMIT. SendTransferChannelRequest 0x78F6BE CField+860
constexpr int32_t kFieldOptMigrateLimit = 0x10;

constexpr user::UserActivities kMigrateBlockers{
    user::UserActivity::kConversation,
    user::UserActivity::kShop,
    user::UserActivity::kTrunkMove,
    user::UserActivity::kLinkSkillRequest,
    user::UserActivity::kMiniRoomSave,
    user::UserActivity::kRewardBoxClaim,
    user::UserActivity::kDirectionMode,
    user::UserActivity::kInGameDirectionMode};

constexpr user::UserActivities kItemUseBlockers{
    user::UserActivity::kShop, user::UserActivity::kMiniRoom,
    user::UserActivity::kMiniRoomSave};

constexpr std::array kItemUseRequests{
    net::opcode::Client::kUserStatChangeItemUseRequest,
    net::opcode::Client::kUserPetFoodItemUseRequest,
    net::opcode::Client::kUserScriptItemUseRequest,
    net::opcode::Client::kNebuliteSocketMountRequest,
    net::opcode::Client::kNebuliteSocketCreateRequest,
    net::opcode::Client::kNebuliteFusionRequest,
    net::opcode::Client::kUserConsumeCashItemUseRequest,
    net::opcode::Client::kUserAdditionalSlotExtendItemUseRequest,
    net::opcode::Client::kUserBridleItemUseRequest,
    net::opcode::Client::kUserSkillLearnItemUseRequest,
    net::opcode::Client::kUserSkillResetItemUseRequest,
    net::opcode::Client::kUserAbilityResetItemUseRequest,
    net::opcode::Client::kUserAbilityChangeItemUseRequest,
    net::opcode::Client::kUserCharSlotIncItemUseRequest,
    net::opcode::Client::kUserKaiserColorChangeItemUseRequest,
    net::opcode::Client::kUserPortalScrollUseRequest,
    net::opcode::Client::kUserUpgradeItemUseRequest,
    net::opcode::Client::kUserUpgradeAssistItemUseRequest,
    net::opcode::Client::kUserHyperUpgradeItemUseRequest,
    net::opcode::Client::kUserExItemUpgradeItemUseRequest,
    net::opcode::Client::kUserEventUpgradeItemUseRequest,
    net::opcode::Client::kUserItemOptionUpgradeItemUseRequest,
    net::opcode::Client::kUserAdditionalOptUpgradeItemUseRequest,
    net::opcode::Client::kUserItemSlotExtendItemUseRequest,
    net::opcode::Client::kUserItemSkillSocketUpgradeItemUseRequest,
    net::opcode::Client::kUserItemSkillOptionUpgradeItemUseRequest,
    net::opcode::Client::kUserFreeMiracleCubeItemUseRequest,
    net::opcode::Client::kUserEquipmentEnchantWithSingleUIRequest,
    net::opcode::Client::kUserItemReleaseRequest,
    net::opcode::Client::kUserMemorialCubeOptionRequest,
    net::opcode::Client::kPetLifeItemUseRequest,
    net::opcode::Client::kUserConsumeHairItemUseRequest,
    net::opcode::Client::kUserLuckyItemUseRequest,
    net::opcode::Client::kPetStatChangeItemUseRequest,
    net::opcode::Client::kPetFoodItemUseRequest,
    net::opcode::Client::kEgoEquipCreateUpgradeItem,
    net::opcode::Client::kUserRequestCreateItemPot,
    net::opcode::Client::kUserRequestIncItemPotLifeSatiety,
    net::opcode::Client::kUserRequestCureItemPotLifeSick,
    net::opcode::Client::kUserRequestComplateToItemPot};

template <size_t N>
consteval size_t MaxItemUseRequestOpcode(
    const std::array<net::opcode::Client, N>& opcodes) {
  size_t max_value = 0;
  for (const net::opcode::Client op : opcodes) {
    const auto raw = std::to_underlying(op);
    if (std::cmp_less(raw, 0)) {
      std::unreachable();
    }
    const auto value = static_cast<size_t>(raw);
    max_value = std::max(max_value, value);
  }
  return max_value;
}

template <size_t Words, size_t N>
consteval std::array<uint64_t, Words> MakeItemUseRequestBits(
    const std::array<net::opcode::Client, N>& opcodes) {
  std::array<uint64_t, Words> bits{};
  for (const net::opcode::Client op : opcodes) {
    const auto value = static_cast<size_t>(std::to_underlying(op));
    bits[value >> 6] |= uint64_t{1} << (value & 63);
  }
  return bits;
}

constexpr auto kItemUseRequestBits =
    MakeItemUseRequestBits<MaxItemUseRequestOpcode(kItemUseRequests) / 64 + 1>(
        kItemUseRequests);

bool IsItemUseRequest(const uint16_t opcode) {
  const size_t word = opcode >> 6;
  return word < kItemUseRequestBits.size() &&
         ((kItemUseRequestBits[word] & (uint64_t{1} << (opcode & 63))) != 0);
}

bool CanMigrateFromField(const user::User& user,
                         const game::field::Field* field,
                         const bool ignore_migrate_limit = false) {
  if (user.mini_room().mini_room_sn() != 0) {
    const auto* room =
        field != nullptr && !user.mini_room().remote_field()
            ? field->mini_room_pool().Find(user.mini_room().mini_room_sn())
            : nullptr;
    if (room == nullptr || !room->IsMiniGame()) {
      return false;
    }
  }
  return field != nullptr && user.state() == user::UserState::kInField &&
         !user.anti_macro().test().active() &&
         (ignore_migrate_limit || (field->field_template().field_limit() &
                                   kFieldOptMigrateLimit) == 0) &&
         user.character_data().character_stat().hp > 0 &&
         !user.Busy(kMigrateBlockers);
}

// A Star Planet field changes only to another hub channel with room
[[nodiscard]] bool CanTransferStarPlanet(
    const game::field::Field& field, const world::Channel& target,
    const std::optional<int32_t> destination) {
  const int32_t destination_field = destination.value_or(field.field_id());
  if (game::constants::IsStarPlanetField(field.field_id()) &&
      (game::constants::IsStarPlanetGameField(field.field_id()) ||
       !GetServerSettings().IsStarPlanetChannel(target.channel_id()))) {
    return false;
  }
  return !game::constants::IsStarPlanetField(destination_field) ||
         (GetServerSettings().IsStarPlanetChannel(target.channel_id()) &&
          HasStarPlanetRoom(target));
}

void SendBuffedChannelNotice(const user::User& user, const uint8_t channel_id) {
  const ServerSettings& settings = GetServerSettings();
  if (!settings.buffed_channels_enabled) {
    return;
  }
  std::string channels;
  for (const uint8_t channel : settings.buffed_channels) {
    channels += channels.empty() ? "" : ", ";
    channels += std::to_string(channel);
  }
  const bool buffed = settings.IsBuffedChannel(channel_id);
  user.socket().SendPacket(net::packets::wvs_context::ScriptProgressMessage(
      std::format("You are now on a {} channel. Channel{} {} {} buffed.",
                  buffed ? "buffed" : "regular",
                  settings.buffed_channels.size() > 1 ? "s" : "", channels,
                  settings.buffed_channels.size() > 1 ? "are" : "is")));
}

void SendKeyMappedInit(const user::User& user) {
  const user::KeyMappedData& keys = user.key_mapped();
  const user::FuncKeyMappedMan& func_keys = keys.func_key_mapped_man;
  net::ClientSocket& socket = user.socket();
  socket.SendPacket(net::packets::key_mapped::FuncKeyMappedInit(
      func_keys,
      game::job::IsBeastTamerJob(user.character_data().character_stat().job)));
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

void LogMalformed(const ChannelServer& server, const user::User& user,
                  const std::string_view request) {
  util::LogWarn("[{}] {} {} refused: malformed", server.name(),
                user.character_id(), request);
}

struct ChannelServer::Impl final : public net::PacketHandler,
                                   public world::party::PartyMailbox,
                                   public world::guild::GuildMailbox,
                                   public world::dojang::DojangRankingMailbox,
                                   public world::friends::FriendMailbox,
                                   public world::tower_rank::TowerRankMailbox,
                                   public world::star_planet::StarPlanetMailbox,
                                   public ChatHome,
                                   public user::WorldNotifier {
  Impl(ChannelServer& owner, net::IoContextPool& network_pool,
       const world::Channel& channel,
       std::shared_ptr<const script::ScriptSnapshot> scripts)
      : owner(owner),
        field_manager(owner.game_context_, channel.channel_id(),
                      std::move(scripts)),
        item_sn_allocator(std::make_shared<game::inventory::ItemSnAllocator>(
            &owner.database_, owner.game_context_.get_executor())),
        reward_box_giver(owner),
        auto_save_timer(owner.game_context_),
        wait_queue(owner),
        squads(owner),
        star_planet_matching(owner),
        star_planet_world_events(owner),
        evolving_entry(owner),
        tcp_server(std::format("ChannelServer {}", channel.name()),
                   network_pool, owner.game_context_, channel.port(), *this,
                   net::SocketOptions{
                       .idle_timeout = kIdleTimeout,
                       .alive_interval = kAliveInterval,
                       .log_packets = LogPacketsEnabled(),
                       .log_quiet_packets = LogMovementPacketsEnabled()}) {}

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;
  void Post(world::party::PartyDelivery delivery) override;
  void Post(world::guild::GuildDelivery delivery) override;
  void Post(world::friends::FriendDelivery delivery) override;
  void Post(world::friends::FriendFind find) override;
  void OnLevelOrJobChanged(const user::User& user) override;
  void OnExpGained(const user::User& user, int64_t exp) override;
  void OnGuildDisbandRequested(const user::User& user) override;
  void OnGuildCapacityRequested(
      const user::User& user,
      std::shared_ptr<user::CharacterSnapshot> snapshot) override;
  void OnGuildNameChangeRequested(const user::User& user,
                                  std::string name) override;
  void OnGuildRankingRequested(const user::User& user) override;
  void OnDojangRankingRequested(const user::User& user) override;
  void OnDojangClear(const user::User& user, uint32_t seconds,
                     int64_t cleared_at) override;
  void OnDojangWeekReset() override;
  bool OnStarPlanetMatchingRequested(user::User& user,
                                     int32_t game_id) override;
  StarPlanetWorldEvents* FindStarPlanetWorldEvents() override {
    return &star_planet_world_events;
  }
  SquadRegistry* FindSquadRegistry() override { return &squads; }
  const game::alba::AlbaRewardTable* FindAlbaRewardTable() const override {
    return owner.alba_rewards_.get();
  }
  void PostDojangRanking(
      uint32_t character_id,
      std::vector<world::dojang::DojangRanker> rows) override;
  void PostDojangWeekResult(uint32_t character_id, int32_t week,
                            uint32_t place) override;
  void PostDojangNotice(std::string text) override;
  void OnTowerRunReported(const user::User& user, int32_t floor,
                          uint32_t seconds) override;
  void OnTowerRankRequested(const user::User& user) override;
  void OnTowerWorldFirst(const user::User& user,
                         world::tower_rank::TowerWorldFirst kind) override;
  void OnTowerRankReset() override;
  void PostTowerRanking(uint32_t character_id, net::OutPacket top,
                        net::OutPacket friends) override;
  void PostTowerWorldFirst(uint32_t character_id,
                           world::tower_rank::TowerWorldFirst kind) override;
  void PostTowerRankNotice(std::string text) override;
  void PostStarPlanetBoard(
      game::star_planet::StarPlanetBoardPtr board) override {
    owner.PostStarPlanetBoard(std::move(board));
  }
  void OnStarPlanetRecordChanged(const user::User& user) override {
    owner.OnStarPlanetRecordChanged(user);
  }
  void OnStarPlanetPresenceChanged(const user::User& user) override {
    owner.OnStarPlanetPresenceChanged(user);
  }
  void OnAllianceCreateRequested(
      const user::User& user, uint32_t partner_id, std::string name,
      std::shared_ptr<user::CharacterSnapshot> snapshot) override;
  void OnAllianceCapacityRequested(
      const user::User& user,
      std::shared_ptr<user::CharacterSnapshot> snapshot) override;
  void OnAllianceNameChangeRequested(const user::User& user,
                                     std::string name) override;
  void OnAllianceNoticeRequested(const user::User& user,
                                 std::string notice) override;
  void OnAllianceDestroyRequested(const user::User& user) override;
  void OnTownPortalChanged(const user::User& user,
                           const world::party::TownPortal& portal) override;
  void OnTownPortalRemoved(const user::User& user,
                           const game::field::FieldKey& field,
                           game::field::TownPortalRemoveType remove) override;
  void CheckChatLine(ChatLineCheck check) override;
  void OnAntiMacroEnded(const user::User& user, uint32_t requester_id,
                        game::anti_macro::AntiMacroEnd end) override;

  void ScheduleAutoSave(
      std::chrono::steady_clock::duration delay = kAutoSaveSweepInterval,
      size_t remaining = 0);
  size_t AutoSaveNow(std::chrono::steady_clock::time_point now,
                     std::chrono::steady_clock::duration min_age,
                     size_t max_count = 0,
                     std::chrono::milliseconds budget = {},
                     bool continuation = false);
  void LeaveGame(user::User& user);
  void Deliver(const world::party::PartyDelivery& delivery);
  void Deliver(const world::guild::GuildDelivery& delivery);
  // The service stored the debt. Pays it once while the same user is here
  void PayGuildRefund(user::User& user,
                      const world::guild::GuildDelivery& delivery);
  // On My Way and the summon answers: the user goes to the mate's spot
  void MoveToGuildMate(user::User& user, uint32_t mate_id);
  void FlushGuildCommitment(user::User& user) const;
  // AccountSessions::CloseEverywhere, on this game context
  void CloseAccount(uint32_t account_id);

  ChannelServer& owner;
  game::field::FieldManager field_manager;
  std::shared_ptr<game::inventory::ItemSnAllocator> item_sn_allocator;
  ChannelRewardBoxGiver reward_box_giver;
  asio::steady_timer auto_save_timer;
  WaitQueue wait_queue;
  SquadRegistry squads;
  StarPlanetMatching star_planet_matching;
  StarPlanetWorldEvents star_planet_world_events;
  game::evolving::EvolvingEntry evolving_entry;
  ClientTable<user::User> users;
  std::unordered_map<uint32_t, user::User*> users_by_character;
  std::vector<user::User*> auto_save_candidates;
  std::vector<uint32_t> auto_save_queue;
  size_t auto_save_cursor = 0;
  net::TcpServer tcp_server;
};

ChannelServer::ChannelServer(
    net::IoContextPool& network_pool, net::IoContextPool& game_pool,
    const world::World& world, const world::Channel& channel,
    AccountSessions& sessions, MigrationRegistry& migrations,
    db::Database& database, world::party::PartyService& party_service,
    std::shared_ptr<const script::ScriptSnapshot> scripts)
    : world_(world),
      channel_(channel),
      game_pool_(game_pool),
      game_context_(game_pool.Next()),
      sessions_(sessions),
      migrations_(migrations),
      database_(database),
      party_service_(party_service),
      shops_(std::make_shared<const game::shop::ShopInfo>()),
      gachapon_(std::make_shared<const game::gachapon::GachaponInfo>()),
      star_planet_data_(
          std::make_shared<const game::star_planet::StarPlanetData>(
              game::star_planet::DefaultStarPlanetData())),
      alba_rewards_(std::make_shared<const game::alba::AlbaRewardTable>()),
      impl_(std::make_unique<Impl>(*this, network_pool, channel,
                                   std::move(scripts))),
      field_manager_(&impl_->field_manager) {
  party_service_.RegisterChannel(channel.channel_id(), *impl_);
  impl_->field_manager.set_shop_directory(world.shop_directory());
  impl_->field_manager.set_world_channel(channel_);
  impl_->field_manager.set_on_user_transferred([this](user::User& user) {
    impl_->evolving_entry.OnFieldChanged(user);
    impl_->squads.OnFieldChanged(user);
    impl_->star_planet_matching.OnFieldChanged(user);
    impl_->star_planet_world_events.OnFieldChanged(user);
    party_service_.OnUserMove(user.character_id(), channel_.channel_id(),
                              MakePartyCharacter(user).field_id);
    RunFieldEnterScripts(*this, user);
  });
  impl_->field_manager.elite_boss_board().set_broadcast(
      [this](const net::OutPacket& packet) { BroadcastToChannel(packet); });
  impl_->field_manager.set_on_reactor_destroyed(
      [this](user::User& user, const game::field::ReactorHitResult& hit) {
        RunReactorScript(*this, user, hit);
      });
  impl_->field_manager.set_on_mob_killed(
      [this](user::User& user, const int32_t template_id) {
        RunMobScript(*this, user, template_id);
      });
  impl_->field_manager.set_user_lookup(
      [this](const uint32_t character_id) { return FindUser(character_id); });
  impl_->field_manager.set_on_pet_pickup(
      [this](user::User& user, const int32_t item_id) {
        if (!RunItemScript(*this, user, kNoItemPosition, item_id)) {
          util::LogWarn("[Pet] {} picked up item {} whose script did not start",
                        user.character_id(), item_id);
        }
      });
  impl_->field_manager.script_engine().set_on_ask_expired(
      [this](user::User& user, const script::ConversationHandle handle) {
        FinishScriptStep(*this, user, handle);
      });
}

ChannelServer::~ChannelServer() = default;

const std::string& ChannelServer::name() const {
  return impl_->tcp_server.name();
}

WaitQueue& ChannelServer::wait_queue() { return impl_->wait_queue; }

SquadRegistry& ChannelServer::squad_registry() { return impl_->squads; }

StarPlanetMatching& ChannelServer::star_planet_matching() {
  return impl_->star_planet_matching;
}

StarPlanetWorldEvents& ChannelServer::star_planet_world_events() {
  return impl_->star_planet_world_events;
}

const StarPlanetWorldEvents& ChannelServer::star_planet_world_events() const {
  return impl_->star_planet_world_events;
}

game::evolving::EvolvingEntry& ChannelServer::evolving_entry() {
  return impl_->evolving_entry;
}

void ChannelServer::set_world_channels(std::vector<ChannelServer*> channels) {
  world_channels_ = std::move(channels);
}

void ChannelServer::ForEachUser(
    const util::FunctionRef<void(user::User&)> visit) const {
  impl_->users.ForEach(visit);
}

void ChannelServer::Start() {
  if (channel_.world_id() == GetServerSettings().worlds.front() &&
      channel_.channel_id() == 0) {
    net::PacketHandlerRegistry<ChannelServer>::Instance().LogRegistrations(
        "ChannelServer");
    command::CommandRegistry::Instance().LogRegistrations();
  }
  impl_->tcp_server.Start();
  sessions_.AddCloser([this](const uint32_t account_id) {
    asio::post(game_context_,
               [this, account_id] { impl_->CloseAccount(account_id); });
  });
  asio::post(game_context_, [this] {
    impl_->field_manager.Start();
    impl_->star_planet_world_events.Start();
    impl_->item_sn_allocator->Prefetch();
    CloseEntrustedShopsAtStart(*this);
    impl_->ScheduleAutoSave(
        AutoSaveInitialDelay(channel_.channel_id(), world_.channels().size()));
  });
}

void ChannelServer::StopNetwork() { impl_->tcp_server.Stop(); }

size_t ChannelServer::Shutdown() {
  const auto shutdown_now = [this] -> size_t {
    stopped_ = true;
    impl_->auto_save_timer.cancel();
    impl_->wait_queue.Stop();
    impl_->squads.Stop();
    impl_->star_planet_matching.Stop();
    impl_->star_planet_world_events.Stop();
    impl_->evolving_entry.Stop();
    impl_->field_manager.EndMiniGamesForShutdown();
    std::vector<std::shared_ptr<net::ClientSocket>> sockets;
    sockets.reserve(impl_->users.size());
    impl_->users.ForEach([&sockets](const user::User& user) {
      sockets.push_back(user.socket().shared_from_this());
    });
    for (const std::shared_ptr<net::ClientSocket>& socket : sockets) {
      try {
        impl_->OnClose(*socket);
      } catch (const std::exception& error) {
        util::LogError("[{}] Saving {} at shutdown threw: {}", name(),
                       socket->address(), error.what());
      } catch (...) {
        util::LogError("[{}] Saving {} at shutdown threw.", name(),
                       socket->address());
      }
      socket->Close();
    }
    impl_->field_manager.Stop();
    return sockets.size();
  };
  if (game_context_.get_executor().running_in_this_thread() ||
      !game_pool_.started() || game_context_.stopped()) {
    return shutdown_now();
  }
  std::promise<size_t> done;
  asio::post(game_context_,
             [&shutdown_now, &done] { done.set_value(shutdown_now()); });
  return done.get_future().get();
}

void ChannelServer::Impl::ScheduleAutoSave(
    const std::chrono::steady_clock::duration delay, const size_t remaining) {
  if (owner.stopped_) {
    return;
  }
  auto_save_timer.expires_after(delay);
  auto_save_timer.async_wait([this, remaining](const asio::error_code& error) {
    if (error || owner.stopped_) {
      return;
    }
    const bool continuation = remaining != 0;
    const size_t limit = continuation
                             ? remaining
                             : AutoSaveSweepLimit(users.size(), users.size(),
                                                  owner.database_.queued());
    const size_t saved =
        AutoSaveNow(std::chrono::steady_clock::now(), kAutoSaveInterval, limit,
                    kAutoSaveWorkBudget, continuation);
    if (saved < limit && auto_save_cursor < auto_save_queue.size()) {
      ScheduleAutoSave(kAutoSaveContinuationDelay, limit - saved);
    } else {
      auto_save_queue.clear();
      auto_save_cursor = 0;
      ScheduleAutoSave();
    }
  });
}

size_t ChannelServer::RunAutoSave(
    const std::chrono::steady_clock::time_point now) {
  return RunAutoSave(now, kAutoSaveInterval);
}

size_t ChannelServer::RunAutoSave(
    const std::chrono::steady_clock::time_point now,
    const std::chrono::steady_clock::duration min_age) {
  if (game_context_.get_executor().running_in_this_thread() ||
      !game_pool_.started() || game_context_.stopped()) {
    return impl_->AutoSaveNow(now, min_age);
  }
  std::promise<size_t> done;
  asio::post(game_context_, [this, now, min_age, &done] {
    done.set_value(impl_->AutoSaveNow(now, min_age));
  });
  return done.get_future().get();
}

size_t ChannelServer::Impl::AutoSaveNow(
    const std::chrono::steady_clock::time_point now,
    const std::chrono::steady_clock::duration min_age, const size_t max_count,
    const std::chrono::milliseconds budget, const bool continuation) {
  if (owner.stopped_) {
    return 0;
  }
  const size_t db_queued = owner.database_.queued();
  if (db_queued >= kAutoSaveMaxDbQueue) {
    auto_save_queue.clear();
    auto_save_cursor = 0;
    return 0;
  }
  const auto started = std::chrono::steady_clock::now();
  const auto save_user = [&](user::User& user) {
    const uint64_t edit_seq = user.save().BeginSave();
    user::CharacterSnapshot snapshot = user.save().SnapshotCharacterData(now);
    std::vector<db::CashCharge> cash_charges = snapshot.cash_charges;
    user::SaveCharacter(
        owner.database_, owner.game_context_.get_executor(),
        std::move(snapshot),
        [weak = user.weak_from_this(), edit_seq,
         cash_charges = std::move(cash_charges)](const bool committed) {
          const std::shared_ptr<user::User> locked = weak.lock();
          if (locked == nullptr) {
            return;
          }
          locked->save().FinishSave(edit_seq, committed);
          if (committed) {
            locked->mutable_account().ForgetCashCharges(cash_charges);
          }
        });
  };
  if (continuation) {
    size_t saved = 0;
    const size_t limit = max_count != 0 ? max_count : auto_save_queue.size();
    while (auto_save_cursor < auto_save_queue.size() && saved < limit) {
      user::User* user = owner.FindUser(auto_save_queue[auto_save_cursor++]);
      if (user == nullptr || user->state() != user::UserState::kInField ||
          !user->dirty() || user->save().save_in_flight()) {
        continue;
      }
      if (min_age > std::chrono::steady_clock::duration::zero() &&
          (now < user->save().last_snapshot_at() ||
           now - user->save().last_snapshot_at() < min_age)) {
        continue;
      }
      save_user(*user);
      ++saved;
      if (budget > std::chrono::milliseconds::zero() &&
          std::chrono::steady_clock::now() - started >= budget) {
        break;
      }
    }
    if (auto_save_cursor >= auto_save_queue.size()) {
      auto_save_queue.clear();
      auto_save_cursor = 0;
    }
    return saved;
  }
  auto_save_queue.clear();
  auto_save_cursor = 0;
  std::vector<user::User*>& candidates = auto_save_candidates;
  candidates.clear();
  users.ForEach([&](user::User& user) {
    if (user.state() == user::UserState::kInField &&
        user.inventory().cash_refresh_pending() &&
        !user.save().save_in_flight()) {
      RefreshCashBalance(owner, user);
    }
    if (user.state() != user::UserState::kInField || !user.dirty() ||
        user.save().save_in_flight()) {
      return;
    }
    if (min_age > std::chrono::steady_clock::duration::zero() &&
        (now < user.save().last_snapshot_at() ||
         now - user.save().last_snapshot_at() < min_age)) {
      return;
    }
    candidates.push_back(&user);
  });
  size_t limit = AutoSaveSweepLimit(users.size(), candidates.size(), db_queued);
  if (max_count != 0) {
    limit = std::min(limit, max_count);
  }
  if (limit == 0) {
    candidates.clear();
    return 0;
  }
  std::ranges::partial_sort(
      candidates, candidates.begin() + static_cast<ptrdiff_t>(limit),
      [](const user::User* a, const user::User* b) {
        return std::tuple(a->save().last_snapshot_at(), a->character_id()) <
               std::tuple(b->save().last_snapshot_at(), b->character_id());
      });
  size_t saved = 0;
  for (size_t i = 0; i < limit; ++i) {
    save_user(*candidates[i]);
    ++saved;
    if (budget > std::chrono::milliseconds::zero() &&
        std::chrono::steady_clock::now() - started >= budget) {
      break;
    }
  }
  if (saved < limit && budget > std::chrono::milliseconds::zero()) {
    auto_save_queue.reserve(limit - saved);
    for (size_t i = saved; i < limit; ++i) {
      auto_save_queue.push_back(candidates[i]->character_id());
    }
  }
  candidates.clear();
  return saved;
}

MigrationTarget ChannelServer::migration_target() const {
  return MigrationTarget{.world_id = channel_.world_id(),
                         .channel_id = channel_.channel_id(),
                         .cash_shop = false};
}

void ChannelServer::Impl::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server.name(), socket.address());
}

void ChannelServer::Impl::OnPacket(net::ClientSocket& socket,
                                   net::InPacket& packet) {
  user::User* user = socket.context<user::User>();
  if (user != nullptr && user->state() != user::UserState::kInField) {
    return;
  }
  if (user != nullptr && user->Busy(kItemUseBlockers) &&
      IsItemUseRequest(net::InPacket(packet.unread()).Decode2())) {
    util::LogDebug("[{}] {} item use refused in a trade or shop",
                   tcp_server.name(), user->character_id());
    user->inventory().ApplyInventoryChange({}, true);
    return;
  }
  if (user != nullptr && RefuseStarPlanetFieldRequest(*user, packet.unread())) {
    return;
  }
  net::DispatchPacket(owner, tcp_server.name(), socket, packet);
}

user::User& ChannelServer::AttachUser(net::ClientSocket& socket,
                                      std::shared_ptr<user::User> user) {
  const size_t attached_before = impl_->users.size();
  user::User& attached = impl_->users.Attach(socket, std::move(user));
  impl_->users_by_character.insert_or_assign(attached.character_id(),
                                             &attached);
  if (impl_->users.size() > attached_before) {
    channel_.AddUser();
  }
  return attached;
}

void ChannelServer::EnterGame(const std::shared_ptr<net::ClientSocket>& socket,
                              MigrationTicket ticket) {
  if (stopped_ || socket->handler_closed()) {
    socket->Close();
    migrations_.Abandon(std::move(ticket));
    return;
  }
  auto* load = std::get_if<CharacterLoad>(&ticket.load);
  if (load == nullptr || socket->context<user::User>() != nullptr) {
    util::LogError("[{}] Character {} could not be loaded.", name(),
                   ticket.character_id);
    socket->Close();
    migrations_.Abandon(std::move(ticket));
    return;
  }
  if (GetServerSettings().mob_maple_points_enabled &&
      !load->account.has_open_cash_charge()) {
    impl_->item_sn_allocator->Prefetch();
    if (impl_->item_sn_allocator->available() == 0) {
      util::LogWarn(
          "[{}] Character {} entry refused: cash charge ID unavailable", name(),
          ticket.character_id);
      socket->Close();
      migrations_.Abandon(std::move(ticket));
      return;
    }
    load->account.AddMaplePoint(0, impl_->item_sn_allocator->Take());
  }
  const bool carries_unsaved = ticket.unsaved_save_seq.has_value();
  const bool restored_cores =
      game::evolving::RestoreInventoryCores(*load->character);
  game::field::NormalizePartyQuestDailyOnLoad(*load->character,
                                              std::chrono::system_clock::now());
  const bool synced_granted_skills = game::field::SyncInstanceGrantedSkills(
      *load->character,
      impl_->field_manager.script_engine().instance_granted_skills());
  auto user = std::make_shared<user::User>(
      socket, ticket.session, std::move(load->account),
      std::move(load->character), load->key_mapped,
      std::move(load->temporary_stats));
  user->familiars().set_carried_familiar_id(load->summoned_familiar_id);
  user->skills().RestoreSkillValues(load->skill_values);
  user->item_use().RestoreADBoard(std::move(load->ad_board));
  user->set_client_identity(ticket.identity);
  user->inventory().set_item_sn_allocator(impl_->item_sn_allocator.get());
  user->inventory().set_reward_box_giver(&impl_->reward_box_giver);
  user->set_world_notifier(impl_.get());
  user::User& entered = AttachUser(*socket, std::move(user));
  if (carries_unsaved || restored_cores || synced_granted_skills) {
    entered.MarkDirty();
  }
  sessions_.Move(
      entered.account_id(), entered.session(), AccountLocation::kChannel,
      [this, weak = entered.weak_from_this()] {
        asio::post(game_context_, [this, weak] {
          if (const auto player = weak.lock(); player && player->in_field()) {
            RefreshCashBalance(*this, *player);
          }
        });
      });
  entered.monster_book().RefreshCodexEquip(false);
  game::commerce::RecoverStaleSettlement(entered);
  game::commerce::ApplyTradeDayReset(entered, util::NowUnixMillis());

  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  const game::character::CharacterStat& stat =
      entered.character_data().character_stat();
  const std::optional<int32_t> hub_fallback =
      StarPlanetEntryFallback(static_cast<int32_t>(stat.pos_map), channel_,
                              ticket.source == MigrationSource::kGame);
  game::field::Field* field = impl_->field_manager.Resolve(
      hub_fallback.value_or(static_cast<int32_t>(stat.pos_map)), now);
  if (field == nullptr) {
    util::LogError("[{}] No field for character {}.", name(),
                   entered.character_id());
    socket->Close();
    return;
  }
  SendEventList(*socket, util::NowUnixMillis());
  PrepareStarPlanetEntry(entered);
  field->AddUser(entered,
                 game::field::TransferTarget{.field_id = field->field_id(),
                                             .portal = stat.portal,
                                             .spawn_position = std::nullopt,
                                             .revive = false,
                                             .white_fade_in_out = false,
                                             .overlap_screen = false},
                 now);
  if (entered.state() != user::UserState::kInField) {
    return;
  }
  RefreshCashBalance(*this, entered);
  game::field::StripPartyQuestItems(
      entered, impl_->field_manager.script_engine().party_quests());
  SendKeyMappedInit(entered);
  socket->SendPacket(net::packets::wvs_context::SetMaplePoint(
      entered.account().maple_point()));
  impl_->field_manager.elite_boss_board().ForEachLive(
      now,
      [&socket](const net::OutPacket& packet) { socket->SendPacket(packet); });
  party_service_.OnUserEnter(MakePartyCharacter(entered));
  if (dojang_service_ != nullptr) {
    dojang_service_->OnUserEnter(channel_.channel_id(), entered.character_id());
  }
  OnStarPlanetUserEnter(entered);
  if (guild_service_ != nullptr) {
    guild_service_->OnUserEnter(MakeGuildCharacter(entered));
  }
  if (chat_server_ != nullptr) {
    chat_server_->OnUserEnter(MakeChatCharacter(entered));
    socket->SendPacket(
        net::packets::field::ChatLetClientConnect(entered.character_id()));
  }
  if (friend_service_ != nullptr) {
    friend_service_->OnUserEnter(MakeFriendCharacter(entered));
  }
  socket->SendPacket(net::packets::wvs_context::EventNameTag(
      entered.character_data().records()));
  socket->SendPacket(net::packets::wvs_context::BlackListLoadDone(
      entered.character_data().records().black_list));
  SendBuffedChannelNotice(entered, field->channel_id());
  LoadRewardBox(*this, entered);
  util::LogInfo("[{}] Character {} entered field {}.", name(),
                entered.character_id(), field->field_id());
  impl_->star_planet_world_events.OnFieldChanged(entered);
  RunFieldEnterScripts(*this, entered);
  if (ticket.shop_link) {
    EnterLinkedShop(*this, entered, *ticket.shop_link);
  }
}

bool ChannelServer::MigrateUser(user::User& user, MigrationTicket ticket) {
  if (stopped_ || user.state() != user::UserState::kInField) {
    return false;
  }
  impl_->wait_queue.OnUserLeave(user.character_id());
  impl_->squads.OnUserLeave(user.character_id());
  impl_->star_planet_matching.OnUserLeave(user.character_id());
  impl_->star_planet_world_events.OnUserLeave(user.character_id());
  impl_->evolving_entry.OnLeave(user.character_id());
  const uint32_t familiar_id = user.familiars().TakeFamiliarForMigration();
  user.skills().CloseTownPortal(game::field::TownPortalRemoveType::kInstant);
  user.profession().CloseDecomposer(
      net::packets::decomposer::DecomposerLeaveReason::kRemoved);
  if (game::field::Field* field = user.field(); field != nullptr) {
    if (game::field::FieldInstance* instance = field->instance()) {
      instance->OnMemberLeaving(user);
    }
    field->RemoveUser(user, game::field::FieldClock::now());
  }
  user.summoned().DropCarriedSummoned(
      game::summoned::SummonedLeaveType::kLeaveField);
  const bool cash_shop = ticket.target.cash_shop;
  impl_->FlushGuildCommitment(user);
  ticket.account_id = user.account_id();
  ticket.character_id = user.character_id();
  ticket.session = user.session();
  ticket.expire_at = MigrationClock::now() + kMigrationTimeout;
  if (user.dirty()) {
    ticket.unsaved_save_seq = user.mutable_character_data().TakeSaveSeq();
  }
  ticket.source = MigrationSource::kGame;
  ticket.resume = nullptr;
  ticket.issuer_connected = true;
  // The cash shop stage init 0x5C71E0 clears CWvsContext's chalkboard
  std::string ad_board =
      cash_shop ? std::string{} : user.item_use().TakeADBoard();
  ticket.load =
      CharacterLoad{.character = user.ReleaseCharacterData(),
                    .key_mapped = user.key_mapped(),
                    .account = user.account(),
                    .temporary_stats = user.buffs().TakeTemporaryStats(),
                    .summoned_familiar_id = familiar_id,
                    .skill_values = user.skills().TakeMigratedSkillValues(),
                    .ad_board = std::move(ad_board)};
  user.set_state(user::UserState::kMigrated);
  if (!migrations_.Issue(ticket)) {
    util::LogError("[{}] No migration ticket left for character {}.", name(),
                   ticket.character_id);
    migrations_.Abandon(std::move(ticket));
    user.set_state(user::UserState::kDetached);
    user.socket().Close();
    return false;
  }
  sessions_.Move(user.account_id(), user.session(),
                 AccountLocation::kMigrating);
  if (const auto found = impl_->users_by_character.find(user.character_id());
      found != impl_->users_by_character.end() && found->second == &user) {
    impl_->users_by_character.erase(found);
  }
  party_service_.OnUserMigrate(
      user.character_id(), cash_shop ? world::party::PartyMigration::kCashShop
                                     : world::party::PartyMigration::kChannel);
  if (dojang_service_ != nullptr) {
    dojang_service_->OnUserLeave(channel_.channel_id(), user.character_id());
  }
  OnStarPlanetUserLeave(user);
  if (guild_service_ != nullptr) {
    guild_service_->OnUserMigrate(user.character_id(), cash_shop);
  }
  if (friend_service_ != nullptr) {
    friend_service_->OnUserMigrate(user.character_id(), cash_shop);
  }
  return true;
}

TransferChannelResult ChannelServer::TransferChannel(
    user::User& user, const uint8_t channel_id,
    const std::chrono::steady_clock::time_point now,
    const std::optional<int32_t> field_id,
    const std::optional<game::mini_room::ShopLink> shop_link) {
  if (!user.migration().TryTransferChannelRequest(now)) {
    return TransferChannelResult::kThrottled;
  }
  const game::field::Field* field = user.field();
  const world::Channel* target = world_.GetChannel(channel_id);
  if (stopped_ || target == nullptr ||
      target->channel_id() == channel_.channel_id() ||
      !CanMigrateFromField(user, field) ||
      !CanTransferStarPlanet(*field, *target, field_id) ||
      impl_->star_planet_matching.BlocksMigration(user.character_id()) ||
      impl_->star_planet_world_events.InWorldEvent(user)) {
    return TransferChannelResult::kRefused;
  }
  game::character::CharacterStat& stat =
      user.mutable_character_data().mutable_character_stat();
  if (field_id.has_value()) {
    stat.pos_map = static_cast<uint32_t>(*field_id);
    stat.portal = game::field::kFreeMarketRoomPortal;
    user.MarkDirty();
  } else {
    // An instanced field saves its instance's exit, whose portal is kept
    const int32_t portal =
        field->instance() != nullptr
            ? stat.portal
            : field->NearestStartPoint(user.position(), stat.portal);
    if (std::cmp_not_equal(stat.portal, portal)) {
      stat.portal = static_cast<uint8_t>(portal);
      user.MarkDirty();
    }
  }
  MigrationTicket ticket;
  ticket.shop_link = shop_link;
  ticket.target = MigrationTarget{.world_id = target->world_id(),
                                  .channel_id = target->channel_id(),
                                  .cash_shop = false};
  ticket.identity = user.client_identity();
  if (!MigrateUser(user, std::move(ticket))) {
    return TransferChannelResult::kRefused;
  }
  user.socket().SendPacket(net::packets::client_socket::MigrateCommand(
      GetServerSettings().public_address, target->port(),
      net::packets::client_socket::DestServerType::kGamePvE));
  util::LogInfo("[{}] Character {} moves to channel {}.", name(),
                user.character_id(), target->name());
  return TransferChannelResult::kMigrated;
}

TransferChannelResult ChannelServer::TransferFreeMarket(
    user::User& user, const uint8_t channel_id, const int32_t field_id,
    const std::chrono::steady_clock::time_point now) {
  const game::field::Field* field = user.field();
  if (field == nullptr || !game::field::IsFreeMarketRoom(field_id) ||
      field->field_template().map_mark() != game::field::kFreeMarketMapMark) {
    return TransferChannelResult::kRefused;
  }
  if (channel_id != channel_.channel_id()) {
    return TransferChannel(user, channel_id, now, field_id);
  }
  if (!user.migration().TryTransferChannelRequest(now)) {
    return TransferChannelResult::kThrottled;
  }
  if (stopped_ || field->field_id() == field_id ||
      !CanMigrateFromField(user, field)) {
    return TransferChannelResult::kRefused;
  }
  game::field::TransferTarget target;
  target.field_id = field_id;
  target.portal = game::field::kFreeMarketRoomPortal;
  impl_->field_manager.TransferUser(user, target,
                                    game::field::FieldClock::now());
  return TransferChannelResult::kMigrated;
}

TransferChannelResult ChannelServer::TransferToHub(
    user::User& user, const uint8_t channel_id,
    const std::chrono::steady_clock::time_point now) {
  const game::field::Field* field = user.field();
  if (field == nullptr ||
      !game::constants::IsStarPlanetWaitingAndGatewayField(field->field_id())) {
    return TransferChannelResult::kRefused;
  }
  if (channel_id != channel_.channel_id()) {
    return TransferChannel(user, channel_id, now,
                           game::constants::kStarPlanetMainEntrance);
  }
  if (!user.migration().TryTransferChannelRequest(now)) {
    return TransferChannelResult::kThrottled;
  }
  if (stopped_ || !CanMigrateFromField(user, field) ||
      !CanTransferStarPlanet(*field, channel_,
                             game::constants::kStarPlanetMainEntrance)) {
    return TransferChannelResult::kRefused;
  }
  game::field::TransferTarget entrance;
  entrance.field_id = game::constants::kStarPlanetMainEntrance;
  impl_->field_manager.TransferUser(user, entrance,
                                    game::field::FieldClock::now());
  return TransferChannelResult::kMigrated;
}

TransferChannelResult ChannelServer::MigrateToCashShop(
    user::User& user, const std::chrono::steady_clock::time_point now) {
  if (!user.migration().TryTransferChannelRequest(now)) {
    return TransferChannelResult::kThrottled;
  }
  const game::field::Field* field = user.field();
  const bool star_planet =
      field != nullptr && game::constants::IsStarPlanetField(field->field_id());
  if (stopped_ || !CanMigrateFromField(user, field, star_planet) ||
      (star_planet &&
       IsStarPlanetCashShopRefused(
           *field, impl_->star_planet_world_events.InWorldEvent(user))) ||
      impl_->star_planet_matching.BlocksMigration(user.character_id())) {
    return TransferChannelResult::kRefused;
  }
  game::character::CharacterStat& stat =
      user.mutable_character_data().mutable_character_stat();
  // An instanced field saves its instance's exit, whose portal is kept
  const int32_t portal =
      field->instance() != nullptr
          ? stat.portal
          : field->NearestStartPoint(user.position(), stat.portal);
  if (std::cmp_not_equal(stat.portal, portal)) {
    stat.portal = static_cast<uint8_t>(portal);
    user.MarkDirty();
  }
  MigrationTicket ticket;
  ticket.target = MigrationTarget{
      .world_id = channel_.world_id(), .channel_id = 0, .cash_shop = true};
  ticket.return_channel_id = channel_.channel_id();
  ticket.identity = user.client_identity();
  if (!MigrateUser(user, std::move(ticket))) {
    return TransferChannelResult::kRefused;
  }
  user.socket().SendPacket(net::packets::client_socket::MigrateCommand(
      GetServerSettings().public_address, GetServerSettings().cash_shop_port,
      net::packets::client_socket::DestServerType::kCashShop));
  util::LogInfo("[{}] Character {} moves to the cash shop.", name(),
                user.character_id());
  return TransferChannelResult::kMigrated;
}

void ChannelServer::Impl::LeaveGame(user::User& user) {
  if (user.state() == user::UserState::kMigrated ||
      user.state() == user::UserState::kDetached) {
    return;
  }
  wait_queue.OnUserLeave(user.character_id());
  squads.OnUserLeave(user.character_id());
  star_planet_matching.OnUserLeave(user.character_id());
  star_planet_world_events.OnUserLeave(user.character_id());
  evolving_entry.OnLeave(user.character_id());
  try {
    user.skills().CloseTownPortal(game::field::TownPortalRemoveType::kInstant);
    user.profession().CloseDecomposer(
        net::packets::decomposer::DecomposerLeaveReason::kRemoved);
    if (game::field::Field* field = user.field(); field != nullptr) {
      if (game::field::FieldInstance* instance = field->instance()) {
        instance->OnMemberLeaving(user);
      }
      field->RemoveUser(user, game::field::FieldClock::now());
    }
  } catch (const std::exception& error) {
    util::LogError("[{}] Removing character {} from its field threw: {}",
                   owner.name(), user.character_id(), error.what());
  }
  FlushGuildCommitment(user);
  // A second character must not read a trunk with this one's move still queued
  auto release = [&sessions = owner.sessions_, account_id = user.account_id(),
                  session = user.session()] {
    sessions.Release(account_id, session);
  };
  if (user.dirty()) {
    const uint64_t save_seq = user.mutable_character_data().TakeSaveSeq();
    std::optional<world::trunk::TrunkSnapshot> trunk =
        user.trunk().SnapshotDirtyTrunk();
    user::SaveCharacter(
        owner.database_,
        user::CharacterSnapshot{
            .character = user.ReleaseCharacterData(),
            .key_mapped = user.key_mapped(),
            .save_seq = save_seq,
            .trunk = std::move(trunk),
            .cash_charges = user.mutable_account().SealCashCharges(),
            .account_services = user.account().changed_services(),
            .account_star_planet = user.account().changed_star_planet_rewards(),
            .rename = user.save().rename()},
        std::move(release));
  } else {
    user::AfterCharacterSaves(owner.database_, user.character_id(),
                              std::move(release));
  }
  owner.party_service_.OnUserLeave(user.character_id());
  if (owner.dojang_service_ != nullptr) {
    owner.dojang_service_->OnUserLeave(owner.channel_.channel_id(),
                                       user.character_id());
  }
  owner.OnStarPlanetUserLeave(user);
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->OnUserLeave(user.character_id());
  }
  if (owner.friend_service_ != nullptr) {
    owner.friend_service_->OnUserLeave(user.character_id());
  }
  if (owner.chat_server_ != nullptr) {
    owner.chat_server_->OnUserLeave(user.character_id(), user.session());
  }
  user.set_state(user::UserState::kDetached);
}

void ChannelServer::Impl::OnClose(net::ClientSocket& socket) {
  if (const std::shared_ptr<user::User> user = users.Detach(socket)) {
    if (user->state() == user::UserState::kMigrated) {
      owner.migrations_.OnIssuerClosed(user->character_id(), user->session());
    }
    if (!owner.stopped_) {
      user->anti_macro().EvadeAntiMacro();
    }
    LeaveGame(*user);
    if (const auto found = users_by_character.find(user->character_id());
        found != users_by_character.end() && found->second == user.get()) {
      users_by_character.erase(found);
    }
    owner.channel_.RemoveUser();
  }
  util::LogInfo("[{}] {} disconnected.", tcp_server.name(), socket.address());
}

world::party::PartyCharacter ChannelServer::MakePartyCharacter(
    const user::User& user) const {
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  const game::field::Field* field = user.field();
  return world::party::PartyCharacter{
      .character_id = user.character_id(),
      .name = stat.character_name,
      .job = stat.job,
      .sub_job = stat.sub_job,
      .level = stat.level,
      .channel_id = channel_.channel_id(),
      .field_id = field != nullptr ? static_cast<uint32_t>(field->field_id())
                                   : world::party::kNoFieldId};
}

void ChannelServer::set_shop_library(ShopLibrary& library) {
  shop_library_ = &library;
  shops_ = library.current();
  library.Subscribe(game_context_,
                    [this](std::shared_ptr<const game::shop::ShopInfo> shops) {
                      shops_ = std::move(shops);
                    });
}

void ChannelServer::set_gachapon_library(GachaponLibrary& library) {
  gachapon_library_ = &library;
  gachapon_ = library.current();
  library.Subscribe(
      game_context_,
      [this](std::shared_ptr<const game::gachapon::GachaponInfo> gachapon) {
        gachapon_ = std::move(gachapon);
      });
}

void ChannelServer::set_reward_library(RewardLibrary& library) {
  reward_library_ = &library;
  impl_->field_manager.set_rewards(library.current());
  library.Subscribe(
      game_context_,
      [this](std::shared_ptr<const game::reward::RewardInfo> rewards) {
        impl_->field_manager.set_rewards(std::move(rewards));
      });
}

void ChannelServer::set_alba_reward_library(AlbaRewardLibrary& library) {
  alba_reward_library_ = &library;
  alba_rewards_ = library.current();
  library.Subscribe(
      game_context_,
      [this](std::shared_ptr<const game::alba::AlbaRewardTable> rewards) {
        alba_rewards_ = std::move(rewards);
      });
}

void ChannelServer::set_field_data_library(FieldDataLibrary& library) {
  field_data_library_ = &library;
  std::ignore = impl_->field_manager.set_field_data(library.current());
  library.Subscribe(
      game_context_,
      [this](std::shared_ptr<const game::field::FieldDataInfo> field_data) {
        const game::field::NpcReloadCount count =
            impl_->field_manager.set_field_data(std::move(field_data));
        util::LogInfo("[{}] Field data reloaded: {} NPCs added, {} removed.",
                      name(), count.added, count.removed);
      });
}

void ChannelServer::set_script_reloader(ScriptReloader& reloader) {
  script_reloader_ = &reloader;
  reloader.Subscribe(
      game_context_,
      [this](std::shared_ptr<const script::ScriptSnapshot> snapshot) {
        impl_->field_manager.script_engine().SetSnapshot(std::move(snapshot));
      });
}

user::User* ChannelServer::FindUser(const uint32_t character_id) const {
  const auto found = impl_->users_by_character.find(character_id);
  return found == impl_->users_by_character.end() ? nullptr : found->second;
}

user::User* ChannelServer::FindUserByName(const std::string_view name) const {
  for (const auto& [character_id, user] : impl_->users_by_character) {
    if (util::EqualsIgnoreCase(
            user->character_data().character_stat().character_name, name)) {
      return user;
    }
  }
  return nullptr;
}

void ChannelServer::LocateUser(std::string name, LocateUserDone done) {
  struct Search {
    LocateUserDone done;
    size_t remaining = 0;
    bool answered = false;
  };
  const auto search = std::make_shared<Search>(
      Search{.done = std::move(done), .remaining = world_channels_.size()});
  if (search->remaining == 0) {
    search->done(std::nullopt);
    return;
  }
  const auto shared_name = std::make_shared<const std::string>(std::move(name));
  for (ChannelServer* channel : world_channels_) {
    asio::post(channel->game_context(), [this, channel, search, shared_name] {
      std::optional<UserLocation> location;
      if (const user::User* user = channel->FindUserByName(*shared_name);
          user != nullptr && user->state() == user::UserState::kInField &&
          user->field() != nullptr) {
        location =
            UserLocation{.character_id = user->character_id(),
                         .account_id = user->account_id(),
                         .channel_id = channel->channel().channel_id(),
                         .field_id = user->field()->field_id(),
                         .instanced = user->field()->instance() != nullptr};
      }
      asio::post(game_context_, [search, location] {
        --search->remaining;
        if (search->answered) {
          return;
        }
        if (location || search->remaining == 0) {
          search->answered = true;
          search->done(location);
        }
      });
    });
  }
}

void ChannelServer::Impl::CloseAccount(const uint32_t account_id) {
  users.ForEach([this, account_id](user::User& user) {
    if (user.account_id() != account_id) {
      return;
    }
    user.anti_macro().DropAntiMacro();
    util::LogInfo("[{}] Closing account {} (character {}) on request.",
                  owner.name(), account_id, user.character_id());
    user.socket().Close();
  });
}

void ChannelServer::Impl::OnAntiMacroEnded(
    const user::User& user, const uint32_t requester_id,
    const game::anti_macro::AntiMacroEnd end) {
  const user::User* requester = owner.FindUser(requester_id);
  if (requester == nullptr || requester->state() != user::UserState::kInField) {
    return;
  }
  requester->socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem,
      std::format("[Lie Detector] {}: {}",
                  user.character_data().character_stat().character_name,
                  game::anti_macro::AntiMacroEndName(end))));
}

void ChannelServer::BroadcastToChannel(const net::OutPacket& packet) const {
  if (stopped_) {
    return;
  }
  const user::User* first = nullptr;
  size_t recipients = 0;
  impl_->users.ForEach([&](const user::User& user) {
    if (user.state() == user::UserState::kInField) {
      user.socket().SendBroadcastPacket(packet);
      first = first == nullptr ? &user : first;
      ++recipients;
    }
  });
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

void ChannelServer::BroadcastToWorld(net::OutPacket packet) const {
  const auto shared = std::make_shared<const net::OutPacket>(std::move(packet));
  for (ChannelServer* channel : world_channels_) {
    asio::post(channel->game_context(),
               [channel, shared] { channel->BroadcastToChannel(*shared); });
  }
}

void ChannelServer::BroadcastToWorldAt(
    net::OutPacket packet, const std::chrono::steady_clock::time_point start) {
  if (start <= std::chrono::steady_clock::now()) {
    BroadcastToWorld(std::move(packet));
    return;
  }
  const auto timer = std::make_shared<asio::steady_timer>(game_context_, start);
  timer->async_wait([this, timer, packet = std::move(packet)](
                        const asio::error_code& error) mutable {
    if (!error && !stopped_) {
      BroadcastToWorld(std::move(packet));
    }
  });
}

void ChannelServer::Impl::Post(world::party::PartyDelivery delivery) {
  asio::post(owner.game_context_,
             [this, delivery = std::move(delivery)] { Deliver(delivery); });
}

// Members in one field see each other's HP bar (CUserRemote::OnReceiveHP)
void ChannelServer::Impl::Deliver(const world::party::PartyDelivery& delivery) {
  user::User* user = owner.FindUser(delivery.character_id);
  if (user == nullptr || user->state() == user::UserState::kDetached) {
    return;
  }
  if (delivery.members) {
    user->party().set_party_members(*delivery.members);
    evolving_entry.OnPartyChanged(*user);
    star_planet_matching.OnPartyChanged(*user);
    game::field::FieldManager::OnPartyChanged(*user);
  }
  if (delivery.packet) {
    user->socket().SendPacket(*delivery.packet);
  }
  if (delivery.hp_peer_count == 0 || user->field() == nullptr) {
    return;
  }
  const net::OutPacket own_hp = net::packets::user_pool::UserReceiveHP(*user);
  for (size_t i = 0; i < delivery.hp_peer_count; ++i) {
    const user::User* peer = owner.FindUser(delivery.hp_peers[i]);
    if (peer == nullptr || peer->field() != user->field()) {
      continue;
    }
    peer->socket().SendPacket(own_hp);
    user->socket().SendPacket(net::packets::user_pool::UserReceiveHP(*peer));
  }
}

void ChannelServer::set_guild_service(world::guild::GuildService& service) {
  guild_service_ = &service;
  service.RegisterChannel(channel_.channel_id(), *impl_);
}

void ChannelServer::set_dojang_service(
    world::dojang::DojangRankingService& service) {
  dojang_service_ = &service;
  service.RegisterChannel(channel_.channel_id(), *impl_);
}

void ChannelServer::Impl::OnDojangRankingRequested(const user::User& user) {
  if (owner.dojang_service_ != nullptr) {
    owner.dojang_service_->ShowRanking(
        owner.channel_.channel_id(), user.character_id(),
        user.character_data().character_stat().character_name);
  }
}

void ChannelServer::Impl::OnDojangClear(const user::User& user,
                                        const uint32_t seconds,
                                        const int64_t cleared_at) {
  if (owner.dojang_service_ != nullptr) {
    owner.dojang_service_->ReportClear(
        user.character_id(),
        user.character_data().character_stat().character_name, seconds,
        cleared_at);
  }
}

void ChannelServer::Impl::OnDojangWeekReset() {
  if (owner.dojang_service_ != nullptr) {
    owner.dojang_service_->ForceReset();
  }
}

bool ChannelServer::Impl::OnStarPlanetMatchingRequested(user::User& user,
                                                        const int32_t game_id) {
  const std::optional<game::constants::StarPlanetMiniGame> game =
      game::constants::ToStarPlanetMiniGame(game_id);
  const game::field::Field* field = user.field();
  if (!game || field == nullptr) {
    return false;
  }
  const int32_t arena = game::constants::IsStarArenaFloor(field->field_id())
                            ? field->field_id()
                            : game::constants::kStarPlanetGateway;
  return star_planet_matching.OpenWindow(user, *game, arena);
}

void ChannelServer::Impl::PostDojangRanking(
    const uint32_t character_id,
    std::vector<world::dojang::DojangRanker> rows) {
  asio::post(owner.game_context_, [this, character_id, rows = std::move(rows)] {
    if (const user::User* user = owner.FindUser(character_id);
        user != nullptr && user->state() == user::UserState::kInField) {
      user->socket().SendPacket(
          net::packets::wvs_context::DojangRankingResult(rows));
    }
  });
}

void ChannelServer::Impl::PostDojangWeekResult(const uint32_t character_id,
                                               const int32_t week,
                                               const uint32_t place) {
  asio::post(owner.game_context_, [this, character_id, week, place] {
    user::User* user = owner.FindUser(character_id);
    if (user == nullptr || user->state() != user::UserState::kInField) {
      return;
    }
    const auto& character = user->character_data();
    const auto applied = util::ParseInt32(
        character.GetQuestEx(game::constants::kDojangEntryRecord,
                             game::constants::kDojangRankWeekKey));
    if (applied.value_or(0) >= week ||
        (place == 0 && util::ParseInt32(character.GetQuest(
                                            game::constants::kDojangPlaceQuest))
                               .value_or(0) == 0)) {
      return;
    }
    user->quests().SetQuestEx(game::constants::kDojangEntryRecord,
                              game::constants::kDojangRankWeekKey,
                              std::to_string(week));
    user->quests().SetQuestRecord(game::constants::kDojangPlaceQuest,
                                  std::to_string(place));
  });
}

void ChannelServer::Impl::PostDojangNotice(std::string text) {
  asio::post(owner.game_context_, [this, text = std::move(text)] {
    owner.BroadcastToChannel(net::packets::wvs_context::BroadcastNotice(text));
  });
}

void ChannelServer::set_tower_rank_service(
    world::tower_rank::TowerRankService& service) {
  tower_rank_service_ = &service;
  service.RegisterChannel(channel_.channel_id(), *impl_);
}

void ChannelServer::set_star_planet_service(
    world::star_planet::StarPlanetService& service) {
  star_planet_service_ = &service;
  service.RegisterChannel(channel_.channel_id(), *impl_);
}

void ChannelServer::Impl::OnTowerRunReported(const user::User& user,
                                             const int32_t floor,
                                             const uint32_t seconds) {
  if (owner.tower_rank_service_ != nullptr) {
    owner.tower_rank_service_->ReportRun(
        {.character_id = user.character_id(),
         .account_id = user.account_id(),
         .name = user.character_data().character_stat().character_name,
         .floor = floor,
         .seconds = seconds,
         .recorded_at = util::NowUnixMillis()});
  }
}

void ChannelServer::Impl::OnTowerRankRequested(const user::User& user) {
  owner.OnTowerRankRequested(user);
}

void ChannelServer::OnTowerRankRequested(const user::User& user) {
  world::tower_rank::TowerRankService* service = tower_rank_service_;
  if (service == nullptr) {
    user.socket().SendPacket(net::packets::wvs_context::TopTowerRankResult({}));
    user.socket().SendPacket(
        net::packets::wvs_context::FriendTowerRankResult({}));
    return;
  }
  const uint8_t channel_id = channel_.channel_id();
  const uint32_t character_id = user.character_id();
  if (friend_service_ != nullptr &&
      friend_service_->GetFriendIds(
          character_id, [service, channel_id,
                         character_id](const world::friends::FriendIds& ids) {
            service->ShowRanking(channel_id, character_id, ids);
          })) {
    return;
  }
  service->ShowRanking(channel_id, character_id, {});
}

void ChannelServer::Impl::OnTowerWorldFirst(
    const user::User& user, const world::tower_rank::TowerWorldFirst kind) {
  if (owner.tower_rank_service_ != nullptr) {
    owner.tower_rank_service_->ReportWorldFirst(
        owner.channel_.channel_id(), kind, user.character_id(),
        user.character_data().character_stat().character_name);
  }
}

void ChannelServer::Impl::OnTowerRankReset() {
  if (owner.tower_rank_service_ != nullptr) {
    owner.tower_rank_service_->Reset();
  }
}

void ChannelServer::Impl::PostTowerRanking(const uint32_t character_id,
                                           net::OutPacket top,
                                           net::OutPacket friends) {
  asio::post(owner.game_context_, [this, character_id, top = std::move(top),
                                   friends = std::move(friends)] {
    if (const user::User* user = owner.FindUser(character_id);
        user != nullptr && user->state() == user::UserState::kInField) {
      user->socket().SendPacket(top);
      user->socket().SendPacket(friends);
    }
  });
}

void ChannelServer::Impl::PostTowerWorldFirst(
    const uint32_t character_id,
    const world::tower_rank::TowerWorldFirst kind) {
  asio::post(owner.game_context_, [this, character_id, kind] {
    const int32_t medal = world::tower_rank::TowerWorldFirstMedal(kind);
    if (medal == 0) {
      return;
    }
    game::reward_box::RewardBoxGrant grant;
    grant.title = "Tower of Oz";
    grant.description = "A world first in the Tower of Oz.";
    game::reward_box::RewardBoxItem item = game::reward_box::MakeGameItemReward(
        medal, 1, grant, util::NowUnixMillis());
    if (user::User* user = owner.FindUser(character_id);
        user != nullptr && user->state() == user::UserState::kInField) {
      const user::ItemDelta delta{.item_id = medal, .count = 1};
      if (!user->inventory().ExchangeItems(std::span(&delta, 1), 0, true)) {
        return;
      }
      if (const std::optional<std::string_view> error =
              user->inventory().GiveRewardBox(std::move(item));
          error) {
        util::LogError("[TowerRank] Character {} lost medal {}: {}",
                       character_id, medal, *error);
      }
      return;
    }
    StoreRewardBox(
        owner.database_, character_id, item, owner.game_context_.get_executor(),
        [character_id, medal](const std::optional<std::string_view> error) {
          if (error) {
            util::LogError("[TowerRank] Character {} lost medal {}: {}",
                           character_id, medal, *error);
          }
        });
  });
}

void ChannelServer::Impl::PostTowerRankNotice(std::string text) {
  asio::post(owner.game_context_, [this, text = std::move(text)] {
    owner.BroadcastToChannel(net::packets::wvs_context::BroadcastNotice(text));
  });
}

void ChannelServer::set_friend_service(world::friends::FriendService& service) {
  friend_service_ = &service;
  service.RegisterChannel(channel_.channel_id(), *impl_);
}

world::friends::FriendCharacter ChannelServer::MakeFriendCharacter(
    const user::User& user) const {
  return world::friends::FriendCharacter{
      .character_id = user.character_id(),
      .account_id = user.account_id(),
      .name = user.character_data().character_stat().character_name,
      .channel_id = channel_.channel_id(),
      .friend_max = user.character_data().ex().friend_max,
      .star_planet = MakeStarFriendPresence(user)};
}

void ChannelServer::Impl::Post(world::friends::FriendFind find) {
  asio::post(owner.game_context_, [this, find = std::move(find)] {
    const user::User* requester = owner.FindUser(find.requester_id);
    if (requester == nullptr ||
        requester->state() != user::UserState::kInField) {
      return;
    }
    const user::User* target = owner.FindUser(find.target_id);
    if (target == nullptr || target->state() != user::UserState::kInField ||
        target->field() == nullptr) {
      requester->socket().SendPacket(net::packets::field::WhisperFound(
          find.reply, find.target_name,
          net::packets::field::WhisperFindResult::kNotFound));
      return;
    }
    requester->socket().SendPacket(net::packets::field::WhisperFindInField(
        find.reply, find.target_name, target->field()->field_id(),
        target->position().x, target->position().y));
  });
}

void ChannelServer::Impl::Post(world::friends::FriendDelivery delivery) {
  asio::post(owner.game_context_, [this, delivery = std::move(delivery)] {
    const user::User* user = owner.FindUser(delivery.character_id);
    if (user != nullptr && user->state() == user::UserState::kInField) {
      user->socket().SendPacket(*delivery.packet);
    }
  });
}

ChatCharacter ChannelServer::MakeChatCharacter(const user::User& user) {
  return ChatCharacter{
      .character_id = user.character_id(),
      .account_id = user.account_id(),
      .session = user.session(),
      .client_key = user.client_identity().client_key,
      .world_id = static_cast<uint8_t>(std::to_underlying(world_.world_id())),
      .home = impl_.get()};
}

void ChannelServer::Impl::CheckChatLine(ChatLineCheck check) {
  asio::post(owner.game_context_, [this, check = std::move(check)] mutable {
    user::User* user = owner.FindUser(check.character_id);
    const bool accepted =
        user != nullptr && user->field() != nullptr &&
        !user->account().IsChatBlocked(util::NowUnixMillis()) &&
        user->mutable_chat_helper().TryChat(check.text, false,
                                            std::chrono::steady_clock::now());
    check.done(accepted, std::move(check.text));
  });
}

world::guild::GuildCharacter ChannelServer::MakeGuildCharacter(
    const user::User& user) const {
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  return world::guild::GuildCharacter{.character_id = user.character_id(),
                                      .name = stat.character_name,
                                      .job = stat.job,
                                      .sub_job = stat.sub_job,
                                      .level = stat.level,
                                      .channel_id = channel_.channel_id(),
                                      .cash_shop = false,
                                      .admin = user.account().IsAdminAccount()};
}

void ChannelServer::Impl::OnLevelOrJobChanged(const user::User& user) {
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  owner.party_service_.OnMemberChanged(user.character_id(), stat.level,
                                       stat.job);
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->OnMemberChanged(user.character_id(), stat.level,
                                          stat.job);
  }
}

void ChannelServer::Impl::OnExpGained(const user::User& user,
                                      const int64_t exp) {
  if (owner.guild_service_ != nullptr && exp > 0) {
    owner.guild_service_->OnExpGained(user.character_id(), exp);
  }
}

void ChannelServer::Impl::OnGuildDisbandRequested(const user::User& user) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->RemoveGuild(user.character_id());
  }
}

void ChannelServer::Impl::OnGuildCapacityRequested(
    const user::User& user, std::shared_ptr<user::CharacterSnapshot> snapshot) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->IncreaseMaxMembers(user.character_id(),
                                             std::move(snapshot));
  }
}

void ChannelServer::Impl::OnGuildNameChangeRequested(const user::User& user,
                                                     std::string name) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->ChangeName(user.character_id(), std::move(name));
  }
}

void ChannelServer::Impl::OnGuildRankingRequested(const user::User& user) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->ShowRanking(user.character_id());
  }
}

void ChannelServer::Impl::OnAllianceCreateRequested(
    const user::User& user, const uint32_t partner_id, std::string name,
    std::shared_ptr<user::CharacterSnapshot> snapshot) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->alliances().Create(
        user.character_id(), partner_id, std::move(name), std::move(snapshot));
  }
}

void ChannelServer::Impl::OnAllianceCapacityRequested(
    const user::User& user, std::shared_ptr<user::CharacterSnapshot> snapshot) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->alliances().IncreaseCapacity(user.character_id(),
                                                       std::move(snapshot));
  }
}

void ChannelServer::Impl::OnAllianceNameChangeRequested(const user::User& user,
                                                        std::string name) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->alliances().ChangeName(user.character_id(),
                                                 std::move(name));
  }
}

void ChannelServer::Impl::OnAllianceNoticeRequested(const user::User& user,
                                                    std::string notice) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->alliances().SetNotice(user.character_id(),
                                                std::move(notice));
  }
}

void ChannelServer::Impl::OnAllianceDestroyRequested(const user::User& user) {
  if (owner.guild_service_ != nullptr) {
    owner.guild_service_->alliances().Destroy(user.character_id());
  }
}

void ChannelServer::Impl::OnTownPortalChanged(
    const user::User& user, const world::party::TownPortal& portal) {
  owner.party_service_.SetTownPortal(user.character_id(), portal);
}

void ChannelServer::Impl::OnTownPortalRemoved(
    const user::User& user, const game::field::FieldKey& field,
    const game::field::TownPortalRemoveType remove) {
  if (game::field::Field* door_field = field_manager.Find(field)) {
    door_field->town_portal_pool().Remove(user.character_id(), remove,
                                          door_field->user_pool());
  }
}

void ChannelServer::Impl::FlushGuildCommitment(user::User& user) const {
  const int64_t exp = user.guild().TakeGuildCommitment();
  if (owner.guild_service_ != nullptr && exp > 0) {
    owner.guild_service_->OnExpGained(user.character_id(), exp);
  }
}

void ChannelServer::Impl::Post(world::guild::GuildDelivery delivery) {
  asio::post(owner.game_context_,
             [this, delivery = std::move(delivery)] { Deliver(delivery); });
}

void ChannelServer::Impl::PayGuildRefund(
    user::User& user, const world::guild::GuildDelivery& delivery) {
  const uint32_t character_id = delivery.character_id;
  const uint64_t request_id = delivery.refund_request_id;
  const int64_t money = delivery.money;
  owner.database_.Run(
      character_id, owner.game_context_.get_executor(),
      [character_id, request_id](db::Connection& connection) {
        return db::HasPendingMoney(connection, character_id, request_id);
      },
      [this, weak = user.weak_from_this(), character_id, request_id,
       money](const db::Result<bool> pending) {
        const std::shared_ptr<user::User> owed = weak.lock();
        if (!pending || !*pending || owed == nullptr ||
            owed->state() != user::UserState::kInField) {
          if (!pending) {
            util::LogError("[{}] Refund {} of character {} was not checked: {}",
                           owner.name(), request_id, character_id,
                           pending.error().message);
          }
          return;
        }
        if (!owed->guild().ClaimPendingMoney(request_id, money)) {
          util::LogWarn(
              "[{}] {} mesos of character {} are kept for the next login.",
              owner.name(), money, character_id);
        }
      });
}

void ChannelServer::Impl::MoveToGuildMate(user::User& user,
                                          const uint32_t mate_id) {
  const user::User* mate = owner.FindUser(mate_id);
  game::field::Field* field = mate == nullptr ? nullptr : mate->field();
  if (field == nullptr || field->instance() != nullptr ||
      user.field() == nullptr || user.field()->instance() != nullptr ||
      user.dead()) {
    user.socket().SendPacket(net::packets::wvs_context::UseGuildSkillErr(
        net::packets::wvs_context::GuildSkillUseError::kNoTarget));
    return;
  }
  field_manager.TransferUser(
      user,
      game::field::TransferTarget{
          .field_id = field->field_id(),
          .instance = game::field::kSharedInstance,
          .portal = 0,
          .spawn_position = game::field::FieldPoint{.x = mate->position().x,
                                                    .y = mate->position().y},
          .revive = false,
          .white_fade_in_out = false,
          .overlap_screen = false},
      game::field::FieldClock::now());
}

void ChannelServer::Impl::Deliver(const world::guild::GuildDelivery& delivery) {
  user::User* user = owner.FindUser(delivery.character_id);
  if (user == nullptr || user->state() != user::UserState::kInField) {
    if (delivery.action == world::guild::GuildDeliveryAction::kRefundMoney) {
      util::LogWarn("[{}] {} mesos of character {} wait for the next login.",
                    owner.name(), delivery.money, delivery.character_id);
    }
    return;
  }
  if (delivery.membership) {
    const world::guild::GuildMembership& old = user->guild().guild_membership();
    const bool guild_changed = old.guild_id != delivery.membership->guild_id;
    user->guild().set_guild_membership(*delivery.membership);
    user->stat().RecalcStats(game::stat::StatLayer::kPassiveSkill);
    if (delivery.remote_view_changed && user->field() != nullptr) {
      const game::guild::GuildMark& mark = delivery.membership->mark;
      user->field()->user_pool().Broadcast(
          net::packets::user_remote::UserGuildNameChanged(user->character_id(),
                                                          mark.guild_name),
          user);
      user->field()->user_pool().Broadcast(
          net::packets::user_remote::UserGuildMarkChanged(user->character_id(),
                                                          mark),
          user);
    }
    if (guild_changed) {
      std::ignore = user->guild().TakeGuildCommitment();
    }
  }
  if (delivery.packet) {
    user->socket().SendPacket(*delivery.packet);
  }
  switch (delivery.action) {
    case world::guild::GuildDeliveryAction::kNone:
      break;
    case world::guild::GuildDeliveryAction::kRefundMoney:
      PayGuildRefund(*user, delivery);
      break;
    case world::guild::GuildDeliveryAction::kUseSkill:
      if (!game::skill::ApplyGuildActiveSkill(
              *user, delivery.skill_id, delivery.skill_level,
              std::chrono::steady_clock::now())) {
        util::LogWarn(
            "[{}] Guild skill {} of character {} was paid but not set.",
            owner.name(), delivery.skill_id, delivery.character_id);
      }
      break;
  }
  if (delivery.move_to_character_id != 0) {
    MoveToGuildMate(*user, delivery.move_to_character_id);
  }
}

}  // namespace lonems::server
