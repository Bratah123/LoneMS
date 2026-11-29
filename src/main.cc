#include <asio/signal_set.hpp>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "game/alba/alba.h"
#include "game/boss/boss_entry.h"
#include "game/cash_shop/cash_shop_loader.h"
#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field_data.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/party_quest/pq_entry.h"
#include "game/field/voyage/voyage_data.h"
#include "game/gachapon/gachapon.h"
#include "game/item/exp_coupon.h"
#include "game/item/item_use.h"
#include "game/item/random_equip.h"
#include "game/job/job_event.h"
#include "game/job/job_remote_view.h"
#include "game/mob/changeable_mob.h"
#include "game/mob/channel_stats.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_skill_level_data.h"
#include "game/quest/quest_entry.h"
#include "game/quest/quest_progress.h"
#include "game/quest/story_reset.h"
#include "game/reward/reward.h"
#include "game/shop/shop.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/summoned/summoned_handler.h"
#include "net/client_version.h"
#include "net/crypto.h"
#include "net/io_context_pool.h"
#include "net/tcp_server.h"
#include "script/binding/declarations.h"
#include "script/script_library.h"
#include "server/alba_reward_library.h"
#include "server/cash_shop/cash_shop_library.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/chat/chat_server.h"
#include "server/field_data_library.h"
#include "server/gachapon_library.h"
#include "server/login/login_server.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/password_hasher.h"
#include "server/reward_library.h"
#include "server/script_reloader.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "server/shop_library.h"
#include "server/star_planet_library.h"
#include "util/load_error.h"
#include "util/log.h"
#include "util/log_file.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/dojang/dojang_ranking.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"
#include "world/party/party_service.h"
#include "world/star_planet/star_planet_service.h"
#include "world/tower_rank/tower_rank.h"
#include "world/world.h"
#include "wz/game_data.h"

namespace {

namespace db = lonems::db;
namespace net = lonems::net;
namespace party = lonems::world::party;
namespace script = lonems::script;
namespace server = lonems::server;
namespace util = lonems::util;
namespace world = lonems::world;
namespace wz = lonems::wz;

// Logs the errors, throws failure when there are any, then logs the warnings
template <typename Library>
auto LoadOrThrow(Library& library, const std::string_view tag,
                 const char* const failure) {
  auto result = library.Load();
  for (const auto& error : result.errors) {
    util::LogError("{} {}", tag, error.ToString());
  }
  if (!result.errors.empty()) {
    throw std::runtime_error(failure);
  }
  if constexpr (requires { result.warnings; }) {
    for (const std::string& warning : result.warnings) {
      util::LogWarn("{} {}", tag, warning);
    }
  }
  return result;
}

int Run() {
  server::InitServerSettings();
  const size_t hardware_threads = std::thread::hardware_concurrency();
  net::IoContextPool network_pool("Network",
                                  server::NetworkThreadCount(hardware_threads));
  net::IoContextPool game_pool("Game",
                               server::GameThreadCount(hardware_threads));
  server::PasswordHasher password_hasher(
      server::PasswordHashThreadCount(hardware_threads));
  std::string_view packet_logging = "off";
  if (server::LogPacketsEnabled()) {
    packet_logging = server::LogMovementPacketsEnabled() ? "all" : "on";
  }
  util::LogInfo(
      "LoneMS v{}.{} starting: {} network threads, {} game threads, {} "
      "password hash threads, AES-NI {}, packet logging {}.",
      net::kVersion, net::kMinorVersion, network_pool.size(), game_pool.size(),
      password_hasher.thread_count(),
      net::AesCipher::UsesAesNi() ? "on" : "off", packet_logging);

  wz::GameData game_data(wz::WzConfig::FromEnvironment());
  const std::filesystem::path mob_skill_level_path =
      lonems::game::mob::MobSkillLevelPathFromEnvironment();
  const lonems::game::mob::MobSkillLevelLoadResult mob_skill_levels =
      lonems::game::mob::LoadMobSkillLevelData(mob_skill_level_path,
                                               game_data.mutable_skill_info());
  for (const util::LoadError& error : mob_skill_levels.errors) {
    util::LogError("[MobSkillLevel] {}", error.ToString());
  }
  if (!mob_skill_levels.errors.empty()) {
    throw std::runtime_error("mob skill levels failed to load");
  }
  util::LogInfo("Mob skill levels: {} supplied from {}.",
                mob_skill_levels.level_count,
                mob_skill_level_path.generic_string());
  if (!lonems::game::field::LoadEncounterData(game_data)) {
    return 1;
  }
  lonems::game::mob::InitMobChannelStats();
  lonems::game::mob::InitEliteMobTables();
  lonems::game::item::InitRandomEquipPool();
  lonems::game::item::InitExpCoupons();
  std::ignore = lonems::game::quest::QuestIndex::Get();
  lonems::game::quest::LogQuestCoverage(game_data.quest_info());
  lonems::game::item::LogItemBuffCoverage(game_data.item_info());
  lonems::game::mob::LogMobSkillCoverage(game_data.mob_info());
  if (!lonems::game::skill::FreezeSkillHandlers() ||
      !lonems::game::combat::FreezeAttackHandlers() ||
      !lonems::game::combat::FreezeDamageBranchHooks() ||
      !lonems::game::summoned::FreezeSummonedHandlers() ||
      !lonems::game::skill::FreezeSkillEvents() ||
      !lonems::game::job::FreezeJobEvents() ||
      !lonems::game::job::FreezeJobRemoteViews() ||
      !lonems::game::mob::FreezeMobBehaviors() ||
      !lonems::game::field::FreezeEncounters() ||
      !lonems::game::field::FreezePartyQuestRules()) {
    return 1;
  }

  const std::filesystem::path boss_entry_path =
      lonems::game::boss::BossEntryPathFromEnvironment();
  const lonems::game::boss::BossEntryLoadResult boss_entries =
      lonems::game::boss::BossEntryInfo::Load(boss_entry_path);
  for (const std::string& error : boss_entries.errors) {
    util::LogError("[BossEntry] {}", error);
  }
  if (!boss_entries.errors.empty()) {
    throw std::runtime_error("boss entry groups failed to load");
  }
  util::LogInfo("Boss entry groups: {} from {}.", boss_entries.group_count,
                boss_entry_path.generic_string());

  const std::filesystem::path pq_entry_path =
      lonems::game::field::PqEntryPathFromEnvironment();
  const lonems::game::field::PqEntryLoadResult pq_entries =
      lonems::game::field::PqEntryInfo::Load(pq_entry_path);
  for (const std::string& error : pq_entries.errors) {
    util::LogError("[PqEntry] {}", error);
  }
  if (!pq_entries.errors.empty()) {
    throw std::runtime_error("pq entry groups failed to load");
  }
  util::LogInfo("PQ entry groups: {} from {}.", pq_entries.group_count,
                pq_entry_path.generic_string());

  const std::filesystem::path quest_entry_path =
      lonems::game::quest::QuestEntryPathFromEnvironment();
  const lonems::game::quest::QuestEntryLoadResult quest_entries =
      lonems::game::quest::QuestEntryInfo::Load(quest_entry_path);
  for (const std::string& error : quest_entries.errors) {
    util::LogError("[QuestEntry] {}", error);
  }
  if (!quest_entries.errors.empty()) {
    throw std::runtime_error("quest entry groups failed to load");
  }
  util::LogInfo("Quest entry groups: {} from {}.", quest_entries.group_count,
                quest_entry_path.generic_string());

  const std::filesystem::path story_reset_path =
      lonems::game::quest::StoryResetPathFromEnvironment();
  const lonems::game::quest::StoryResetLoadResult story_resets =
      lonems::game::quest::StoryResetTable::Load(story_reset_path);
  for (const std::string& error : story_resets.errors) {
    util::LogError("[StoryReset] {}", error);
  }
  if (!story_resets.errors.empty()) {
    throw std::runtime_error("story reset groups failed to load");
  }
  util::LogInfo("Story reset groups: {} from {}.", story_resets.group_count,
                story_reset_path.generic_string());

  const std::filesystem::path changeable_mob_path =
      lonems::game::mob::ChangeableMobPathFromEnvironment();
  const lonems::game::mob::ChangeableMobLoadResult changeable_mobs =
      lonems::game::mob::ChangeableMobTable::Load(changeable_mob_path);
  for (const std::string& error : changeable_mobs.errors) {
    util::LogError("[ChangeableMob] {}", error);
  }
  if (!changeable_mobs.errors.empty()) {
    throw std::runtime_error("changeable mob stats failed to load");
  }
  util::LogInfo("Changeable mob rows: {} from {}.", changeable_mobs.row_count,
                changeable_mob_path.generic_string());

  if (lonems::game::field::VoyageData::Get() == nullptr) {
    throw std::runtime_error("voyage routes failed their WZ checks");
  }

  script::ScriptLibrary script_library(
      script::ScriptLibrary::RootFromEnvironment());
  const script::ScriptLoadResult scripts = script_library.Load();
  for (const script::ScriptLoadError& error : scripts.errors) {
    util::LogError("[Script] {}: {}", error.path, error.message);
  }
  if (!scripts.errors.empty()) {
    throw std::runtime_error("scripts failed to compile");
  }
  util::LogInfo("Scripts: {} scripts and {} modules compiled from {}.",
                scripts.snapshot->scripts.size(),
                scripts.snapshot->modules.size(),
                script_library.root().generic_string());
  server::ScriptReloader script_reloader(script_library);

  server::ShopLibrary shop_library(
      lonems::game::shop::ShopRootFromEnvironment());
  const lonems::game::shop::ShopLoadResult shops =
      LoadOrThrow(shop_library, "[Shop]", "shop files failed to load");
  util::LogInfo("Shops: {} shops from {}.", shops.info->shops().size(),
                shop_library.root().generic_string());
  lonems::game::shop::LogShopCoverage(*shops.info);

  server::GachaponLibrary gachapon_library(
      lonems::game::gachapon::GachaponRootFromEnvironment());
  const lonems::game::gachapon::GachaponLoadResult gachapon = LoadOrThrow(
      gachapon_library, "[Gachapon]", "gachapon files failed to load");
  util::LogInfo("Gachapon: {} pools, {} entries and {} notices from {}.",
                gachapon.info->pools().size(), gachapon.info->entry_count(),
                gachapon.info->notices().size(),
                gachapon_library.root().generic_string());

  server::RewardLibrary reward_library(
      lonems::game::reward::RewardRootFromEnvironment());
  const lonems::game::reward::RewardLoadResult rewards =
      LoadOrThrow(reward_library, "[Reward]", "reward files failed to load");
  util::LogInfo(
      "Rewards: {} mobs, {} reactors, {} entries and {} global drops from {}.",
      rewards.info->mobs().size(), rewards.info->reactors().size(),
      rewards.info->entry_count(), rewards.info->globals().size(),
      reward_library.root().generic_string());

  server::AlbaRewardLibrary alba_reward_library(
      lonems::game::alba::AlbaRewardPathFromEnvironment());
  const lonems::game::alba::AlbaRewardLoadResult alba_rewards = LoadOrThrow(
      alba_reward_library, "[Alba]", "part-time job rewards failed to load");
  util::LogInfo("Alba rewards: {} special equips from {}.",
                alba_rewards.info->special_equip_count(),
                alba_reward_library.root().generic_string());

  server::FieldDataLibrary field_data_library(
      lonems::game::field::FieldDataRootFromEnvironment());
  const lonems::game::field::FieldDataLoadResult field_data =
      LoadOrThrow(field_data_library, "[Field]", "field files failed to load");
  util::LogInfo("Field data: {} fields, {} custom NPCs from {}.",
                field_data.info->fields().size(), field_data.info->npc_count(),
                field_data_library.root().generic_string());

  server::CashShopLibrary cash_shop_library(
      lonems::game::cash_shop::CashShopRootFromEnvironment());
  const lonems::game::cash_shop::CashShopLoadResult catalog = LoadOrThrow(
      cash_shop_library, "[CashShop]", "the cash shop catalog failed to load");
  util::LogInfo(
      "Cash shop: {} commodities, {} on sale, SetCashShop {} bytes plus "
      "CharacterData, from {}.",
      catalog.info->commodities().size(), catalog.info->on_sale_count(),
      catalog.set_cash_shop_bytes, cash_shop_library.root().generic_string());

  server::StarPlanetLibrary star_planet_library(
      lonems::game::star_planet::StarPlanetRootFromEnvironment());
  const lonems::game::star_planet::StarPlanetLoadResult star_planet_data =
      LoadOrThrow(star_planet_library, "[StarPlanet]",
                  "Star Planet files failed to load");
  util::LogInfo("Star Planet: {} games, {} typing words from {}.",
                star_planet_data.info->games.size(),
                star_planet_data.info->typing_words.size(),
                star_planet_library.root().generic_string());

  db::Database database(db::DbConfig::FromEnvironment(),
                        server::kDatabaseConnectionCount);

  const std::vector<world::World> worlds = world::MakeWorlds();
  server::AccountSessions sessions;
  server::MigrationRegistry migrations(sessions, database);

  party::PartyServices parties;
  for (const world::World& world : worlds) {
    static_cast<void>(parties.Add(game_pool.Next(), database,
                                  std::to_underlying(world.world_id())));
  }
  world::guild::GuildServices guilds;
  world::dojang::DojangRankingServices dojang;
  for (const world::World& world : worlds) {
    dojang.Add(game_pool.Next(), database,
               std::to_underlying(world.world_id()));
    static_cast<void>(guilds.Add(game_pool.Next(), database,
                                 std::to_underlying(world.world_id())));
  }
  world::tower_rank::TowerRankServices tower_rank;
  for (const world::World& world : worlds) {
    tower_rank.Add(game_pool.Next(), database,
                   std::to_underlying(world.world_id()));
  }
  world::star_planet::StarPlanetServices star_planet;
  for (const world::World& world : worlds) {
    star_planet
        .Add(game_pool.Next(), database, std::to_underlying(world.world_id()))
        .SetData(star_planet_library.current());
  }
  star_planet_library.Subscribe(
      game_pool.Main(),
      [&star_planet,
       &worlds](const std::shared_ptr<
                const lonems::game::star_planet::StarPlanetData>& data) {
        for (const world::World& world : worlds) {
          star_planet.Find(std::to_underlying(world.world_id()))->SetData(data);
        }
      });
  world::friends::FriendServices friends;
  for (const world::World& world : worlds) {
    static_cast<void>(friends.Add(game_pool.Next(), database,
                                  std::to_underlying(world.world_id())));
  }
  server::ChatServer chat_server(network_pool, game_pool,
                                 server::GetServerSettings().chat_port);
  chat_server.set_guild_services(guilds);
  chat_server.set_friend_services(friends);
  chat_server.Start();
  migrations.set_on_game_ticket_abandoned(
      [&parties, &guilds, &friends,
       &chat_server](const server::MigrationTicket& ticket) {
        chat_server.OnUserLeave(ticket.character_id, ticket.session);
        const auto world_id = std::to_underlying(ticket.target.world_id);
        if (party::PartyService* service = parties.Find(world_id)) {
          service->OnUserLeave(ticket.character_id);
        }
        if (world::guild::GuildService* service = guilds.Find(world_id)) {
          service->OnUserLeave(ticket.character_id);
        }
        if (world::friends::FriendService* service = friends.Find(world_id)) {
          service->OnUserLeave(ticket.character_id);
        }
      });

  server::LoginServer login_server(network_pool, game_pool, database,
                                   password_hasher, worlds, sessions,
                                   migrations, parties);
  login_server.set_guild_services(guilds);
  login_server.set_dojang_services(dojang);
  login_server.set_tower_rank_services(tower_rank);
  login_server.set_star_planet_services(star_planet);
  login_server.set_friend_services(friends);
  login_server.set_alba_reward_library(alba_reward_library);
  login_server.Start();

  std::vector<std::unique_ptr<server::ChannelServer>> channel_servers;
  channel_servers.reserve(server::GetServerSettings().channel_count());
  for (const world::World& world : worlds) {
    for (const world::Channel& channel : world.channels()) {
      channel_servers.push_back(std::make_unique<server::ChannelServer>(
          network_pool, game_pool, world, channel, sessions, migrations,
          database, *parties.Find(std::to_underlying(world.world_id())),
          scripts.snapshot));
      channel_servers.back()->set_shop_library(shop_library);
      channel_servers.back()->set_gachapon_library(gachapon_library);
      channel_servers.back()->set_dojang_service(
          *dojang.Find(std::to_underlying(world.world_id())));
      channel_servers.back()->set_tower_rank_service(
          *tower_rank.Find(std::to_underlying(world.world_id())));
      channel_servers.back()->set_star_planet_library(star_planet_library);
      channel_servers.back()->set_star_planet_service(
          *star_planet.Find(std::to_underlying(world.world_id())));
      channel_servers.back()->set_reward_library(reward_library);
      channel_servers.back()->set_alba_reward_library(alba_reward_library);
      channel_servers.back()->set_field_data_library(field_data_library);
      channel_servers.back()->set_cash_shop_library(cash_shop_library);
      channel_servers.back()->set_script_reloader(script_reloader);
      channel_servers.back()->set_guild_service(
          *guilds.Find(std::to_underlying(world.world_id())));
      channel_servers.back()->set_friend_service(
          *friends.Find(std::to_underlying(world.world_id())));
      channel_servers.back()->set_chat_server(chat_server);
    }
  }
  for (const world::World& world : worlds) {
    std::vector<server::ChannelServer*> world_channels;
    for (const std::unique_ptr<server::ChannelServer>& channel_server :
         channel_servers) {
      if (&channel_server->world() == &world) {
        world_channels.push_back(channel_server.get());
      }
    }
    for (server::ChannelServer* channel_server : world_channels) {
      channel_server->set_world_channels(world_channels);
    }
  }
  for (const std::unique_ptr<server::ChannelServer>& channel_server :
       channel_servers) {
    channel_server->Start();
  }

  server::CashShopServer cash_shop_server(
      network_pool, game_pool, worlds, sessions, migrations, database, parties,
      cash_shop_library, server::GetServerSettings().cash_shop_port);
  cash_shop_server.set_guild_services(guilds);
  cash_shop_server.set_friend_services(friends);
  cash_shop_server.set_chat_server(chat_server);
  cash_shop_server.Start();

  std::chrono::steady_clock::time_point shutdown_started;
  asio::signal_set signals(network_pool.Main(), SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code&, const int signal_number) {
    shutdown_started = std::chrono::steady_clock::now();
    util::LogInfo("[Shutdown] {} received, closing the listeners.",
                  signal_number == SIGINT ? "SIGINT" : "SIGTERM");
    login_server.StopNetwork();
    cash_shop_server.StopNetwork();
    chat_server.StopNetwork();
    for (const std::unique_ptr<server::ChannelServer>& channel_server :
         channel_servers) {
      channel_server->StopNetwork();
    }
    network_pool.Stop();
  });

  net::StartSendStatsLog(network_pool.Main(), server::kSendStatsLogInterval);
  parties.Start();
  guilds.Start();
  dojang.Start();
  tower_rank.Start();
  star_planet.Start();
  friends.Start();
  database.Start();
  password_hasher.Start();
  game_pool.Start();
  for (const world::World& world : worlds) {
    star_planet.Find(std::to_underlying(world.world_id()))->WaitUntilReady();
  }
  game_pool.Fence();
  network_pool.Start();
  network_pool.Join();

  password_hasher.Stop();
  password_hasher.Join();
  game_pool.Fence();

  const size_t login_clients = login_server.Shutdown();
  util::LogInfo("[Shutdown] {} login connections closed after {:.0f} ms.",
                login_clients, util::MillisSince(shutdown_started));
  size_t channel_users = 0;
  for (const std::unique_ptr<server::ChannelServer>& channel_server :
       channel_servers) {
    channel_users += channel_server->Shutdown();
  }
  util::LogInfo("[Shutdown] {} users left {} channels after {:.0f} ms.",
                channel_users, channel_servers.size(),
                util::MillisSince(shutdown_started));
  const size_t cash_shop_users = cash_shop_server.Shutdown();
  util::LogInfo("[Shutdown] {} users left the cash shop after {:.0f} ms.",
                cash_shop_users, util::MillisSince(shutdown_started));
  const size_t chat_sessions = chat_server.Shutdown();
  util::LogInfo("[Shutdown] {} chat connections closed after {:.0f} ms.",
                chat_sessions, util::MillisSince(shutdown_started));

  do {
    dojang.Drain();
    tower_rank.Drain();
    star_planet.Drain();
    parties.Drain();
    guilds.Drain();
    friends.Drain();
    game_pool.Fence();
    migrations.ExpireAll();
    database.WaitUntilIdle();
    game_pool.Fence();
    dojang.Drain();
    tower_rank.Drain();
    star_planet.Drain();
    parties.Drain();
    guilds.Drain();
    friends.Drain();
  } while (database.in_flight() > 0);
  util::LogInfo(
      "[Shutdown] Tickets expired, parties, guilds and callbacks drained after "
      "{:.0f} ms, stopping the threads.",
      util::MillisSince(shutdown_started));

  game_pool.Stop();
  game_pool.Join();
  util::LogInfo("[Shutdown] Threads stopped after {:.0f} ms.",
                util::MillisSince(shutdown_started));
  migrations.ExpireAll();
  database.Shutdown();
  util::LogInfo("[Shutdown] Saved everything after {:.0f} ms, freeing memory.",
                util::MillisSince(shutdown_started));
  return EXIT_SUCCESS;
}

}  // namespace

int main(const int argc, char** argv) {
  const std::span<char*> arguments(argv, static_cast<size_t>(argc));
  try {
    if (arguments.size() > 1 &&
        std::string_view(arguments[1]) == "--emit-script-types") {
      const std::filesystem::path script_root =
          script::ScriptLibrary::RootFromEnvironment();
      script::WriteDeclarationFiles(script_root / "types");
      script::WriteEncounterSignals(script_root / "lib" / "generated");
      return EXIT_SUCCESS;
    }
    util::OpenLogFile(util::LogDirectoryFromEnvironment());
    util::InstallCrashLogging();
    const int exit_code = Run();
    util::LogInfo("LoneMS stopped.");
    return exit_code;
  } catch (const std::exception& exception) {
    util::LogError("LoneMS failed to start: {}", exception.what());
    return EXIT_FAILURE;
  }
}
