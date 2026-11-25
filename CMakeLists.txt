cmake_minimum_required(VERSION 3.25)
project(LoneMS LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(LONEMS_CCACHE "Compile through ccache when it is installed" ON)
if (LONEMS_CCACHE)
    file(GLOB LONEMS_CCACHE_HINTS "$ENV{LOCALAPPDATA}/Microsoft/WinGet/Packages/Ccache.Ccache_*/ccache-*")
    find_program(LONEMS_CCACHE_PROGRAM ccache HINTS ${LONEMS_CCACHE_HINTS})
    if (LONEMS_CCACHE_PROGRAM)
        set(CMAKE_C_COMPILER_LAUNCHER ${LONEMS_CCACHE_PROGRAM})
        set(CMAKE_CXX_COMPILER_LAUNCHER ${LONEMS_CCACHE_PROGRAM})
    endif ()
endif ()

include(FetchContent)
FetchContent_Declare(
    asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG asio-1-36-0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(asio)

add_library(asio INTERFACE)
target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/asio/include)
target_compile_definitions(asio INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED)
if (WIN32)
    target_compile_definitions(asio INTERFACE _WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(asio INTERFACE ws2_32 mswsock)
endif ()

FetchContent_Declare(
    argon2
    GIT_REPOSITORY https://github.com/P-H-C/phc-winner-argon2.git
    GIT_TAG 20190702
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(argon2)

add_library(argon2 STATIC
    ${argon2_SOURCE_DIR}/src/argon2.c
    ${argon2_SOURCE_DIR}/src/core.c
    ${argon2_SOURCE_DIR}/src/encoding.c
    ${argon2_SOURCE_DIR}/src/ref.c
    ${argon2_SOURCE_DIR}/src/thread.c
    ${argon2_SOURCE_DIR}/src/blake2/blake2b.c
)
target_include_directories(argon2 SYSTEM PUBLIC ${argon2_SOURCE_DIR}/include)
target_compile_definitions(argon2 PRIVATE ARGON2_NO_THREADS)

set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_WEB OFF CACHE BOOL "" FORCE)
set(LUAU_EXTERN_C OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    luau
    GIT_REPOSITORY https://github.com/luau-lang/luau.git
    GIT_TAG 0.744
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(luau)
get_property(luau_targets DIRECTORY ${luau_SOURCE_DIR} PROPERTY BUILDSYSTEM_TARGETS)
foreach (luau_target ${luau_targets})
    set_target_properties(${luau_target} PROPERTIES EXCLUDE_FROM_ALL TRUE)
    get_target_property(luau_target_type ${luau_target} TYPE)
    if (MINGW AND NOT luau_target_type STREQUAL "INTERFACE_LIBRARY")
        target_compile_options(${luau_target} PRIVATE -Wno-attributes -Wno-format -Wno-format-extra-args)
    endif ()
endforeach ()

FetchContent_Declare(
    tomlplusplus
    GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
    GIT_TAG v3.4.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR header-only
)
FetchContent_MakeAvailable(tomlplusplus)
add_library(tomlplusplus INTERFACE)
target_include_directories(tomlplusplus SYSTEM INTERFACE ${tomlplusplus_SOURCE_DIR}/include)
target_compile_definitions(tomlplusplus INTERFACE TOML_EXCEPTIONS=0)

file(GLOB MARIADB_WINDOWS_ROOTS "$ENV{ProgramFiles}/MariaDB*" "$ENV{ProgramFiles}/MariaDB/MariaDB Connector C*")
find_path(MARIADB_INCLUDE_DIR mysql.h
    HINTS ${MARIADB_ROOT} ${MARIADB_WINDOWS_ROOTS}
    PATH_SUFFIXES include/mysql include/mariadb mariadb mysql include
)
find_library(MARIADB_LIBRARY NAMES mariadb libmariadb
    HINTS ${MARIADB_ROOT} ${MARIADB_WINDOWS_ROOTS}
    PATH_SUFFIXES lib lib/mariadb lib64
)
if (NOT MARIADB_INCLUDE_DIR OR NOT MARIADB_LIBRARY)
    message(FATAL_ERROR "MariaDB Connector/C not found. Linux: install libmariadb-dev. Windows: install MariaDB or Connector/C, or pass -DMARIADB_ROOT=<dir>.")
endif ()
add_library(mariadb INTERFACE)
target_include_directories(mariadb SYSTEM INTERFACE ${MARIADB_INCLUDE_DIR})
target_link_libraries(mariadb INTERFACE ${MARIADB_LIBRARY})

add_library(lonems_core OBJECT
    src/account/account.cc
    src/command/command.cc
    src/command/admin_commands.cc
    src/command/player_commands.cc
    src/command/tester_commands.cc
    src/db/account_repository.cc
    src/db/cash_shop_repository.cc
    src/db/character_repository.cc
    src/db/connection.cc
    src/db/database.cc
    src/db/friend_repository.cc
    src/db/guild_repository.cc
    src/db/pending_money_repository.cc
    src/db/party_repository.cc
    src/db/linked_skill_repository.cc
    src/db/reward_box_repository.cc
    src/db/statements.cc
    src/db/trunk_repository.cc
    src/db/entrusted_shop_repository.cc
    src/client/client_dump_log.cc
    src/client/client_environment.cc
    src/game/boss/boss_entry.cc
    src/game/cash_shop/cash_shop.cc
    src/game/cash_shop/cash_shop_loader.cc
    src/game/character/avatar_data.cc
    src/game/character/avatar_look.cc
    src/game/character/character_card.cc
    src/game/character/character_data.cc
    src/game/character/character_data_codec.cc
    src/game/character/character_records.cc
    src/game/character/character_stat.cc
    src/game/character/timed_record.cc
    src/game/android/android.cc
    src/game/anti_macro/anti_macro.cc
    src/game/anti_macro/anti_macro_image.cc
    src/game/skill_pet/skill_pet.cc
    src/game/familiar/familiar.cc
    src/game/pet/pet.cc
    src/game/inventory/bag.cc
    src/game/inventory/inventory.cc
    src/game/inventory/inventory_change.cc
    src/game/inventory/item_sn_allocator.cc
    src/game/character/core_aura/core_aura.cc
    src/game/character/cosmetic/beauty_album.cc
    src/game/character/cosmetic/cosmetic.cc
    src/game/character/inner_ability/inner_ability.cc
    src/game/character/level.cc
    src/game/character/new_character.cc
    src/game/chat/chat.cc
    src/game/combat/active_skill_consume.cc
    src/game/combat/attack_handler.cc
    src/game/combat/grenade.cc
    src/game/combat/calc_damage/attack_post_step.cc
    src/game/combat/calc_damage/calc_damage.cc
    src/game/combat/calc_damage/calc_damage_magic.cc
    src/game/combat/calc_damage/calc_damage_max.cc
    src/game/combat/calc_damage/calc_damage_mob.cc
    src/game/combat/calc_damage/calc_damage_physical.cc
    src/game/combat/calc_damage/calc_damage_summon.cc
    src/game/combat/calc_damage/damage_branch.cc
    src/game/combat/calc_damage/set_damaged.cc
    src/game/combat/combat.cc
    src/game/combat/add_attack.cc
    src/game/combat/damage_replay.cc
    src/game/combat/summoned_damage_replay.cc
    src/game/event/event_list.cc
    src/game/revive/revive.cc
    src/game/reward_box/reward_box.cc
    src/game/rune_stone/rune_stone.cc
    src/game/field/field.cc
    src/game/field/field_falling_catcher.cc
    src/game/field/field_time_zone.cc
    src/game/field/field_timer_gauge.cc
    src/game/field/field_mob_chain.cc
    src/game/field/follow_character.cc
    src/game/field/field_data.cc
    src/game/field/field_elite_mob.cc
    src/game/field/field_instance.cc
    src/game/field/instance_lives.cc
    src/game/field/field_manager.cc
    src/game/field/mob_behavior_context.cc
    src/game/field/pool/mob_pool.cc
    src/game/field/pool/drop_pool.cc
    src/game/field/pool/summoned_pool.cc
    src/game/field/pool/affected_area_pool.cc
    src/game/field/pool/debuff_obj_pool.cc
    src/game/field/pool/obtacle_atom_pool.cc
    src/game/field/pool/field_attack_obj_pool.cc
    src/game/field/pool/open_gate_pool.cc
    src/game/field/pool/town_portal_pool.cc
    src/game/field/pool/rune_stone_pool.cc
    src/game/field/pool/employee_pool.cc
    src/game/field/pool/falling_catcher_pool.cc
    src/game/field/pool/mini_room_pool.cc
    src/game/mini_room/mini_games/mini_game.cc
    src/game/mini_room/mini_room.cc
    src/game/mini_room/mini_games/omok.cc
    src/game/mini_room/mini_games/mini_game_room.cc
    src/game/mini_room/mini_games/memory_game.cc
    src/game/mini_room/shop/shop.cc
    src/game/mini_room/shop/shop_directory.cc
    src/game/field/move_path.cc
    src/game/field/pool/npc_pool.cc
    src/game/field/pool/reactor_pool.cc
    src/game/field/pool/user_pool.cc
    src/game/field/free_market/free_market.cc
    src/game/field/mirror_dungeon/mirror_dungeon.cc
    src/game/evolving/evolving_system.cc
    src/game/evolving/evolving_entry.cc
    src/game/field/growth_helper/growth_helper.cc
    src/game/field/quick_move/quick_move.cc
    src/game/item/item.cc
    src/game/item/equipment_enchant.cc
    src/game/item/exp_coupon.cc
    src/game/item/ex_grade_option.cc
    src/game/item/item_upgrade.cc
    src/game/item/potential.cc
    src/game/item/nebulite.cc
    src/game/item/soul_weapon.cc
    src/game/item/item_growth.cc
    src/game/item/item_slot.cc
    src/game/item/item_use.cc
    src/game/item/random_equip.cc
    src/game/item/reset_item.cc
    src/game/item/zero_weapon.cc
    src/game/mob/mob.cc
    src/game/mob/channel_stats.cc
    src/game/mob/changeable_mob.cc
    src/game/mob/elite_mob/elite_mob.cc
    src/game/monster_book/monster_book.cc
    src/game/mob/mob_behavior.cc
    src/game/mob/mob_buff_stage.cc
    src/game/mob/mob_skill.cc
    src/game/mob/mob_teleport.cc
    src/game/mob/mob_zone_effects.cc
    src/game/mob/seperate_soul.cc
    src/game/npc/npc.cc
    src/game/quest/quest_act.cc
    src/game/quest/quest_demand.cc
    src/game/quest/quest_entry.cc
    src/game/quest/quest_progress.cc
    src/game/shop/shop.cc
    src/game/gachapon/gachapon.cc
    src/game/reward/reward.cc
    src/game/job/job.cc
    src/game/job/job_event.cc
    src/game/job/job_remote_view.cc
    src/game/skill/cygnus/cygnus.cc
    src/game/skill/cygnus/flame_wizard/flame_wizard.cc
    src/game/skill/cygnus/flame_wizard/flame_wizard2.cc
    src/game/skill/cygnus/flame_wizard/flame_wizard3.cc
    src/game/skill/cygnus/flame_wizard/flame_wizard4.cc
    src/game/skill/cygnus/night_walker/night_walker.cc
    src/game/skill/cygnus/night_walker/night_walker2.cc
    src/game/skill/cygnus/night_walker/night_walker3.cc
    src/game/skill/cygnus/night_walker/night_walker4.cc
    src/game/skill/cygnus/noblesse.cc
    src/game/skill/cygnus/soul_fighter/soul_fighter.cc
    src/game/skill/cygnus/soul_fighter/soul_fighter2.cc
    src/game/skill/cygnus/soul_fighter/soul_fighter3.cc
    src/game/skill/cygnus/soul_fighter/soul_fighter4.cc
    src/game/skill/cygnus/striker/striker.cc
    src/game/skill/cygnus/striker/striker2.cc
    src/game/skill/cygnus/striker/striker3.cc
    src/game/skill/cygnus/striker/striker4.cc
    src/game/skill/cygnus/wind_breaker/wind_breaker.cc
    src/game/skill/cygnus/wind_breaker/wind_breaker2.cc
    src/game/skill/cygnus/wind_breaker/wind_breaker3.cc
    src/game/skill/cygnus/wind_breaker/wind_breaker4.cc
    src/game/skill/heroes/evan/evan.cc
    src/game/skill/heroes/evan/evan2.cc
    src/game/skill/heroes/evan/evan3.cc
    src/game/skill/heroes/evan/evan4.cc
    src/game/skill/heroes/evan/evan5.cc
    src/game/skill/heroes/evan/evan6.cc
    src/game/skill/heroes/evan/evan7.cc
    src/game/skill/heroes/evan/evan8.cc
    src/game/skill/heroes/evan/evan9.cc
    src/game/skill/heroes/evan/evan10.cc
    src/game/skill/heroes/aran/aran.cc
    src/game/skill/heroes/aran/aran1.cc
    src/game/skill/heroes/aran/aran2.cc
    src/game/skill/heroes/aran/aran3.cc
    src/game/skill/heroes/aran/aran4.cc
    src/game/skill/heroes/phantom/phantom.cc
    src/game/skill/heroes/mercedes/mercedes.cc
    src/game/skill/heroes/mercedes/mercedes_jr.cc
    src/game/skill/heroes/mercedes/mercedes1.cc
    src/game/skill/heroes/mercedes/mercedes2.cc
    src/game/skill/heroes/mercedes/mercedes3.cc
    src/game/skill/heroes/mercedes/mercedes4.cc
    src/game/skill/heroes/phantom/phantom_jr.cc
    src/game/skill/heroes/phantom/phantom1.cc
    src/game/skill/heroes/phantom/phantom2.cc
    src/game/skill/heroes/phantom/phantom3.cc
    src/game/skill/heroes/phantom/phantom4.cc
    src/game/skill/heroes/shade/fox_spirit.cc
    src/game/skill/heroes/shade/shade_jr.cc
    src/game/skill/heroes/shade/shade1.cc
    src/game/skill/heroes/shade/shade2.cc
    src/game/skill/heroes/shade/shade3.cc
    src/game/skill/heroes/shade/shade4.cc
    src/game/skill/heroes/shade/soul_splitter.cc
    src/game/skill/heroes/luminous/luminous.cc
    src/game/skill/heroes/luminous/luminous_jr.cc
    src/game/skill/heroes/luminous/luminous1.cc
    src/game/skill/heroes/luminous/luminous2.cc
    src/game/skill/heroes/luminous/luminous3.cc
    src/game/skill/heroes/luminous/luminous4.cc
    src/game/skill/nova/a_burster/a_burster.cc
    src/game/skill/nova/a_burster/a_burster_jr.cc
    src/game/skill/nova/a_burster/a_burster1.cc
    src/game/skill/nova/a_burster/a_burster2.cc
    src/game/skill/nova/a_burster/a_burster3.cc
    src/game/skill/nova/a_burster/a_burster4.cc
    src/game/skill/nova/kaiser/kaiser.cc
    src/game/skill/nova/kaiser/kaiser2.cc
    src/game/skill/nova/kaiser/kaiser3.cc
    src/game/skill/nova/kaiser/kaiser4.cc
    src/game/skill/resistance/battle_mage/battle_mage.cc
    src/game/skill/resistance/battle_mage/bmage1.cc
    src/game/skill/resistance/battle_mage/bmage2.cc
    src/game/skill/resistance/battle_mage/bmage3.cc
    src/game/skill/resistance/battle_mage/bmage4.cc
    src/game/skill/resistance/citizen.cc
    src/game/skill/resistance/mechanic/mechanic.cc
    src/game/skill/resistance/mechanic/mechanic1.cc
    src/game/skill/resistance/mechanic/mechanic2.cc
    src/game/skill/resistance/mechanic/mechanic3.cc
    src/game/skill/resistance/mechanic/mechanic4.cc
    src/game/skill/resistance/mechanic/open_gate.cc
    src/game/skill/resistance/mechanic/robot.cc
    src/game/skill/resistance/xenon/xenon.cc
    src/game/skill/resistance/xenon/xenon2.cc
    src/game/skill/resistance/xenon/xenon3.cc
    src/game/skill/resistance/xenon/xenon4.cc
    src/game/skill/resistance/xenon/xenon_jr.cc
    src/game/skill/resistance/wild_hunter/wild_hunter.cc
    src/game/skill/resistance/wild_hunter/wild_hunter2.cc
    src/game/skill/resistance/wild_hunter/wild_hunter3.cc
    src/game/skill/resistance/wild_hunter/wild_hunter4.cc
    src/game/skill/sengoku/kanna/kanna.cc
    src/game/skill/sengoku/kanna/haku.cc
    src/game/skill/sengoku/kanna/kanna1.cc
    src/game/skill/sengoku/kanna/kanna2.cc
    src/game/skill/sengoku/kanna/kanna3.cc
    src/game/skill/sengoku/kanna/kanna4.cc
    src/game/skill/sengoku/hayato/hayato.cc
    src/game/skill/sengoku/hayato/hayato1.cc
    src/game/skill/sengoku/hayato/hayato2.cc
    src/game/skill/sengoku/hayato/hayato3.cc
    src/game/skill/sengoku/hayato/hayato4.cc
    src/game/skill/zero/zero.cc
    src/game/skill/zero/zero_chain.cc
    src/game/skill/zero/zero_jr.cc
    src/game/skill/zero/zero1.cc
    src/game/skill/zero/zero2.cc
    src/game/skill/zero/zero3.cc
    src/game/skill/zero/zero4.cc
    src/game/skill/beast_tamer/beast_tamer.cc
    src/game/skill/beast_tamer/beast_tamer1.cc
    src/game/skill/beast_tamer/beast_tamer2.cc
    src/game/skill/beast_tamer/beast_tamer3.cc
    src/game/skill/beast_tamer/beast_tamer4.cc
    src/game/skill/beast_tamer/beast_tamer_extras.cc
    src/game/skill/mihile/mihile.cc
    src/game/skill/mihile/mihile2.cc
    src/game/skill/mihile/mihile3.cc
    src/game/skill/mihile/mihile4.cc
    src/game/skill/resistance/demon/davenger.cc
    src/game/skill/resistance/demon/davenger1.cc
    src/game/skill/resistance/demon/davenger2.cc
    src/game/skill/resistance/demon/davenger3.cc
    src/game/skill/resistance/demon/davenger4.cc
    src/game/skill/resistance/demon/demon.cc
    src/game/skill/resistance/demon/dslayer1.cc
    src/game/skill/resistance/demon/dslayer2.cc
    src/game/skill/resistance/demon/dslayer3.cc
    src/game/skill/resistance/demon/dslayer4.cc
    src/game/skill/explorer/archer/archer.cc
    src/game/skill/explorer/archer/bowmaster.cc
    src/game/skill/explorer/archer/crossbowman.cc
    src/game/skill/explorer/archer/hunter.cc
    src/game/skill/explorer/archer/marksman.cc
    src/game/skill/explorer/archer/ranger.cc
    src/game/skill/explorer/archer/sniper.cc
    src/game/skill/explorer/beginner.cc
    src/game/skill/explorer/explorer.cc
    src/game/skill/explorer/magician/archmage_fire_poison.cc
    src/game/skill/explorer/magician/archmage_thunder_cold.cc
    src/game/skill/explorer/magician/bishop.cc
    src/game/skill/explorer/magician/cleric.cc
    src/game/skill/explorer/magician/mage_fire_poison.cc
    src/game/skill/explorer/magician/mage_thunder_cold.cc
    src/game/skill/explorer/magician/magician.cc
    src/game/skill/explorer/magician/priest.cc
    src/game/skill/explorer/magician/wizard_fire_poison.cc
    src/game/skill/explorer/magician/wizard_thunder_cold.cc
    src/game/skill/explorer/pirate/buccaneer.cc
    src/game/skill/explorer/pirate/cannon_shooter.cc
    src/game/skill/explorer/pirate/cannon_shooter2.cc
    src/game/skill/explorer/pirate/cannon_shooter3.cc
    src/game/skill/explorer/pirate/cannon_shooter4.cc
    src/game/skill/explorer/pirate/captain.cc
    src/game/skill/explorer/pirate/gunslinger.cc
    src/game/skill/explorer/pirate/infighter.cc
    src/game/skill/explorer/pirate/jett.cc
    src/game/skill/explorer/pirate/jett2.cc
    src/game/skill/explorer/pirate/jett3.cc
    src/game/skill/explorer/pirate/jett4.cc
    src/game/skill/explorer/pirate/jett_chain.cc
    src/game/skill/explorer/pirate/pirate.cc
    src/game/skill/explorer/pirate/valkyrie.cc
    src/game/skill/explorer/pirate/viper.cc
    src/game/skill/explorer/rogue/assassin.cc
    src/game/skill/explorer/rogue/dual1.cc
    src/game/skill/explorer/rogue/dual2.cc
    src/game/skill/explorer/rogue/dual3.cc
    src/game/skill/explorer/rogue/dual4.cc
    src/game/skill/explorer/rogue/dual5.cc
    src/game/skill/explorer/rogue/hermit.cc
    src/game/skill/explorer/rogue/night_lord.cc
    src/game/skill/explorer/rogue/rogue.cc
    src/game/skill/explorer/rogue/shadower.cc
    src/game/skill/explorer/rogue/thief.cc
    src/game/skill/explorer/rogue/thief_master.cc
    src/game/skill/explorer/warrior/crusader.cc
    src/game/skill/explorer/warrior/dark_knight.cc
    src/game/skill/explorer/warrior/dragon_knight.cc
    src/game/skill/explorer/warrior/fighter.cc
    src/game/skill/explorer/warrior/hero.cc
    src/game/skill/explorer/warrior/knight.cc
    src/game/skill/explorer/warrior/page.cc
    src/game/skill/explorer/warrior/paladin.cc
    src/game/skill/explorer/warrior/spearman.cc
    src/game/skill/explorer/warrior/warrior.cc
    src/game/skill/guild/guild_skill.cc
    src/game/skill/instance_table.cc
    src/game/skill/item_skill/decent.cc
    src/game/skill/item_skill/equip_summon.cc
    src/game/skill/item_skill/equipment_skill.cc
    src/game/skill/item_skill/item_skill.cc
    src/game/skill/party_aura.cc
    src/game/skill/riding.cc
    src/game/skill/rune_stone.cc
    src/game/skill/admin.cc
    src/game/skill/skill.cc
    src/game/skill/skill_event.cc
    src/game/skill/skill_handler.cc
    src/game/skill/area_dot_request.cc
    src/game/skill/town_portal.cc
    src/game/skill/skill_level.cc
    src/game/stat/basic_stat.cc
    src/game/stat/clear_secondary_stat.cc
    src/game/stat/real_equip.cc
    src/game/stat/secondary_stat.cc
    src/game/stat/stat_bonus.cc
    src/game/stat/temporary_stat.cc
    src/game/summoned/summoned.cc
    src/game/summoned/summoned_handler.cc
    src/net/handlers/cash_shop/cash_shop_handler.cc
    src/net/handlers/client_socket/alive_handler.cc
    src/net/handlers/field/field_handler.cc
    src/net/handlers/field/field_attack_obj_handler.cc
    src/net/handlers/field/open_gate_handler.cc
    src/net/handlers/field/town_portal_handler.cc
    src/net/handlers/field/rune_stone_handler.cc
    src/net/handlers/field/timer_gauge_handler.cc
    src/net/handlers/field/chat_handler.cc
    src/net/handlers/user/func_key_mapped_handler.cc
    src/net/handlers/user/mob_zone_handler.cc
    src/net/handlers/user/return_teleport_handler.cc
    src/net/handlers/user/rootabyss_enter_handler.cc
    src/net/handlers/login/login_handler.cc
    src/net/handlers/login/character_card_handler.cc
    src/net/handlers/client_socket/migrate_in_handler.cc
    src/net/handlers/field/mob_handler.cc
    src/net/handlers/field/npc_handler.cc
    src/net/handlers/field/reactor_handler.cc
    src/net/handlers/field/growth_helper_handler.cc
    src/net/handlers/field/quick_move_handler.cc
    src/net/handlers/field/transfer_channel_handler.cc
    src/net/handlers/field/transfer_field_handler.cc
    src/net/handlers/field/transfer_free_market_handler.cc
    src/net/handlers/wvs_context/character_info_handler.cc
    src/net/handlers/wvs_context/event_list_handler.cc
    src/net/handlers/wvs_context/reward_box_handler.cc
    src/net/handlers/wvs_context/revive_handler.cc
    src/net/handlers/wvs_context/inventory_handler.cc
    src/net/handlers/wvs_context/android_handler.cc
    src/net/handlers/wvs_context/item_use_handler.cc
    src/net/handlers/wvs_context/jett_core_handler.cc
    src/net/handlers/wvs_context/item_upgrade_handler.cc
    src/net/handlers/wvs_context/potential_handler.cc
    src/net/handlers/wvs_context/nebulite_handler.cc
    src/net/handlers/wvs_context/soul_weapon_handler.cc
    src/net/handlers/ego_equip/ego_equip_handler.cc
    src/net/handlers/mirror_dungeon/mirror_dungeon_handler.cc
    src/net/handlers/wvs_context/evolving_handler.cc
    src/net/handlers/time_gate/time_gate_handler.cc
    src/net/handlers/equipment_enchant/equipment_enchant_handler.cc
    src/net/handlers/gold_hammer/gold_hammer_handler.cc
    src/net/handlers/wvs_context/link_skill_handler.cc
    src/net/handlers/wvs_context/migrate_to_cash_shop_handler.cc
    src/net/handlers/wvs_context/character_potential_handler.cc
    src/net/handlers/wvs_context/monster_book_handler.cc
    src/net/handlers/wvs_context/quest_handler.cc
    src/net/handlers/wvs_context/drop_handler.cc
    src/net/handlers/wvs_context/alliance_handler.cc
    src/net/handlers/wvs_context/friend_handler.cc
    src/net/handlers/wvs_context/black_list_handler.cc
    src/net/handlers/wvs_context/guild_handler.cc
    src/net/handlers/wvs_context/party_handler.cc
    src/net/handlers/wvs_context/wait_queue_handler.cc
    src/net/handlers/wvs_context/party_skill_summon_handler.cc
    src/net/handlers/wvs_context/wild_hunter_handler.cc
    src/net/handlers/wvs_context/skill_handler.cc
    src/net/handlers/wvs_context/stat_handler.cc
    src/net/handlers/wvs_context/wvs_context_handler.cc
    src/net/handlers/wvs_context/chair_handler.cc
    src/net/handlers/vec_ctrl_user/fall_damage_handler.cc
    src/net/handlers/user/area_dot_handler.cc
    src/net/handlers/user/add_attack_handler.cc
    src/net/handlers/user/anti_macro_handler.cc
    src/net/handlers/user/lapidification_handler.cc
    src/net/handlers/user/steal_skill_handler.cc
    src/net/handlers/user/attack_handler.cc
    src/net/handlers/user/combo_handler.cc
    src/net/handlers/user/force_atom_handler.cc
    src/net/handlers/user/direction_handler.cc
    src/net/handlers/user/holidom_handler.cc
    src/net/handlers/user/angelic_buster_handler.cc
    src/net/handlers/user/kaiser_handler.cc
    src/net/handlers/user/bless_of_darkness_handler.cc
    src/net/handlers/user/zero_handler.cc
    src/net/handlers/user/beast_tamer_handler.cc
    src/net/handlers/user/level_up_present_handler.cc
    src/net/handlers/user/beauty_album_handler.cc
    src/net/handlers/user/repeat_skill_handler.cc
    src/net/handlers/user/ban_map_handler.cc
    src/net/handlers/user/revive_handler.cc
    src/net/handlers/user/passive_skill_handler.cc
    src/net/handlers/user/portal_handler.cc
    src/net/handlers/user/quest_handler.cc
    src/net/handlers/user/skill_use_handler.cc
    src/net/handlers/user/user_handler.cc
    src/net/handlers/wvs_context/follow_character_handler.cc
    src/net/handlers/user/user_look_handler.cc
    src/net/handlers/client_socket/connect_handler.cc
    src/net/handlers/client_socket/private_server_handler.cc
    src/net/handlers/script/script_handler.cc
    src/net/handlers/shop_dlg/shop_handler.cc
    src/net/handlers/gachapon_renewal/gachapon_handler.cc
    src/net/handlers/trunk_dlg/trunk_handler.cc
    src/net/handlers/mini_room/mini_room_handler.cc
    src/net/handlers/store_bank_dlg/store_bank_handler.cc
    src/net/handlers/wvs_context/entrusted_shop_handler.cc
    src/net/handlers/android/android_handler.cc
    src/net/handlers/dragon/dragon_handler.cc
    src/net/handlers/fox_man/fox_man_handler.cc
    src/net/handlers/skill_pet/skill_pet_handler.cc
    src/net/handlers/familiar/familiar_handler.cc
    src/net/handlers/pet/pet_handler.cc
    src/net/handlers/summoned/summoned_handler.cc
    src/net/handlers/wvs_context/familiar_handler.cc
    src/net/handlers/wvs_context/pet_handler.cc
    src/net/handlers/wvs_app/wvs_app_handler.cc
    src/net/handlers/chat_socket/chat_room_handler.cc
    src/net/handlers/chat_socket/group_chat_handler.cc
    src/net/handlers/chat_socket/login_handler.cc
    src/net/client_socket.cc
    src/net/crypto.cc
    src/net/io_context_pool.cc
    src/net/opcodes.cc
    src/net/packets/cash_shop/cash_shop_packet.cc
    src/net/packets/wvs_context/character_info_packet.cc
    src/net/packets/wvs_context/event_list_packet.cc
    src/net/packets/wvs_context/reward_box_packet.cc
    src/net/packets/client_socket/client_socket_packet.cc
    src/net/packets/chat_socket/chat_socket_packet.cc
    src/net/packets/field/field_packet.cc
    src/net/packets/key_mapped/key_mapped_packet.cc
    src/net/packets/login/login_packet.cc
    src/net/packets/wvs_context/inventory_packet.cc
    src/net/packets/wvs_context/cube_packet.cc
    src/net/packets/wvs_context/message_packet.cc
    src/net/packets/wvs_context/character_potential_packet.cc
    src/net/packets/wvs_context/monster_book_packet.cc
    src/net/packets/wvs_context/skill_packet.cc
    src/net/packets/wvs_context/soul_collection_packet.cc
    src/net/packets/field/mob_pool_packet.cc
    src/net/packets/field/drop_pool_packet.cc
    src/net/packets/field/affected_area_packet.cc
    src/net/packets/field/field_attack_obj_packet.cc
    src/net/packets/field/open_gate_packet.cc
    src/net/packets/field/town_portal_packet.cc
    src/net/packets/field/rune_stone_packet.cc
    src/net/packets/field/npc_pool_packet.cc
    src/net/packets/field/reactor_pool_packet.cc
    src/net/packets/wvs_context/alliance_packet.cc
    src/net/packets/wvs_context/anti_macro_packet.cc
    src/net/packets/wvs_context/party_skill_summon_packet.cc
    src/net/packets/wvs_context/friend_packet.cc
    src/net/packets/wvs_context/black_list_packet.cc
    src/net/packets/wvs_context/broadcast_packet.cc
    src/net/packets/wvs_context/guild_packet.cc
    src/net/packets/wvs_context/party_packet.cc
    src/net/packets/wvs_context/town_portal_packet.cc
    src/net/packets/wvs_context/zero_packet.cc
    src/net/packets/user/zero_packet.cc
    src/net/packets/user/beast_tamer_packet.cc
    src/net/packets/user/level_up_present_packet.cc
    src/net/packets/user/beauty_album_packet.cc
    src/net/packets/ego_equip/ego_equip_packet.cc
    src/net/packets/mirror_dungeon/mirror_dungeon_packet.cc
    src/net/packets/wvs_context/evolving_packet.cc
    src/net/packets/user/quest_packet.cc
    src/net/packets/script/script_man_packet.cc
    src/net/packets/shop_dlg/shop_dlg_packet.cc
    src/net/packets/gachapon_renewal/gachapon_renewal_packet.cc
    src/net/packets/trunk_dlg/trunk_packet.cc
    src/net/packets/mini_room/mini_room_packet.cc
    src/net/packets/mini_room/mini_games/mini_game_packet.cc
    src/net/packets/mini_room/shop/shop_packet.cc
    src/net/packets/field/employee_pool_packet.cc
    src/net/packets/store_bank_dlg/store_bank_packet.cc
    src/net/packets/wvs_context/entrusted_shop_packet.cc
    src/net/packets/wvs_context/bohab_manager_packet.cc
    src/net/packets/wvs_context/buy_limit_packet.cc
    src/net/packets/stage/stage_packet.cc
    src/net/packets/android/android_packet.cc
    src/net/packets/dragon/dragon_packet.cc
    src/net/packets/fox_man/fox_man_packet.cc
    src/net/packets/skill_pet/skill_pet_packet.cc
    src/net/packets/familiar/familiar_packet.cc
    src/net/packets/pet/pet_packet.cc
    src/net/packets/summoned/summoned_packet.cc
    src/net/packets/field/user_pool_packet.cc
    src/net/packets/user/temporary_stat_packet.cc
    src/net/packets/user/user_packet.cc
    src/net/packets/user/follow_character_packet.cc
    src/net/packets/user/wait_queue_packet.cc
    src/net/packets/user/in_game_direction_packet.cc
    src/net/packets/user/item_upgrade_packet.cc
    src/net/packets/user/nebulite_packet.cc
    src/net/packets/user/soul_weapon_packet.cc
    src/net/packets/equipment_enchant/equipment_enchant_packet.cc
    src/net/packets/gold_hammer/gold_hammer_packet.cc
    src/net/packets/user/user_remote_packet.cc
    src/net/packets/wvs_context/wvs_context_packet.cc
    src/world/alliance/alliance.cc
    src/world/alliance/alliance_service.cc
    src/world/guild/guild.cc
    src/world/guild/guild_bbs.cc
    src/world/friends/friend.cc
    src/world/friends/friend_service.cc
    src/world/guild/guild_service.cc
    src/world/party/party.cc
    src/world/party/party_service.cc
    src/world/trunk/trunk.cc
    src/script/binding/binding.cc
    src/script/binding/declarations.cc
    src/script/binding/direction_binding.cc
    src/script/binding/field_binding.cc
    src/script/binding/global_binding.cc
    src/script/binding/instance_binding.cc
    src/script/binding/party_quest_binding.cc
    src/script/binding/spawn.cc
    src/script/binding/item_binding.cc
    src/script/binding/npc_binding.cc
    src/script/binding/portal_binding.cc
    src/script/binding/quest_binding.cc
    src/script/binding/reactor_binding.cc
    src/script/binding/user_binding.cc
    src/script/script_compiler.cc
    src/script/event_script.cc
    src/script/party_quest_config.cc
    src/script/script_engine.cc
    src/script/script_library.cc
    src/script/script_message.cc
    src/script/script_resolver.cc
    src/script/script_vm.cc
    src/server/cash_shop/cash_shop_library.cc
    src/server/cash_shop/cash_shop_server.cc
    src/server/channel/channel_server.cc
    src/server/channel/event_list.cc
    src/server/channel/npc_shop.cc
    src/server/channel/trunk.cc
    src/server/channel/mini_room.cc
    src/server/channel/mini_room/shop/entrusted_shop.cc
    src/server/channel/mini_room/shop/shop_scanner.cc
    src/server/channel/wait_queue.cc
    src/server/channel/user_drop.cc
    src/server/channel/reward_box.cc
    src/server/channel/script_conversation.cc
    src/server/chat/chat_server.cc
    src/server/login/login_client.cc
    src/server/login/login_server.cc
    src/server/migration/account_sessions.cc
    src/server/migration/migration.cc
    src/server/password_hasher.cc
    src/server/data_library.cc
    src/server/script_reloader.cc
    src/server/shop_library.cc
    src/server/gachapon_library.cc
    src/server/reward_library.cc
    src/server/field_data_library.cc
    src/server/server_settings.cc
    src/user/character_save.cc
    src/user/user.cc
    src/user/key_mapped/func_key_mapped_man.cc
    src/user/key_mapped/key_mapped_data.cc
    src/user/key_mapped/macro_sys_man.cc
    src/user/key_mapped/quickslot_key_mapped_man.cc
    src/util/buffer_pool.cc
    src/util/jpeg.cc
    src/util/log.cc
    src/util/mapped_file.cc
    src/util/password_hash.cc
    src/util/toml_reader.cc
    src/world/channel.cc
    src/world/world.cc
    src/world/world_information.cc
    src/world/world_service.cc
    src/wz/field_attack_obj_info.cc
    src/wz/inner_ability_info.cc
    src/wz/waiting_lines_boss_info.cc
    src/wz/field_info.cc
    src/wz/game_data.cc
    src/wz/item_info.cc
    src/wz/item_option_info.cc
    src/wz/mob_info.cc
    src/wz/elite_mob_info.cc
    src/wz/effect_art_info.cc
    src/wz/monster_book_info.cc
    src/wz/npc_info.cc
    src/wz/quest_info.cc
    src/wz/android_info.cc
    src/wz/familiar_info.cc
    src/wz/core_info.cc
    src/wz/level_up_incentive_info.cc
    src/wz/fox_man_info.cc
    src/wz/mirror_dungeon_info.cc
    src/wz/time_gate_info.cc
    src/wz/p_quest_info.cc
    src/wz/pet_info.cc
    src/wz/reactor_info.cc
    src/wz/rune_stone_info.cc
    src/wz/skill_formula.cc
    src/wz/skill_info.cc
    src/wz/soul_collection_info.cc
    src/wz/string_info.cc
    src/wz/wz_package.cc
    src/db/dojang_ranking_repository.cc
    src/game/field/dojang/dojang.cc
    src/game/field/dojang/dojang_skill.cc
    src/net/packets/wvs_context/dojang_packet.cc
    src/world/dojang/dojang_ranking.cc
    src/game/mini_room/trading_room.cc
    src/wz/commerce_info.cc
    src/game/commerce/commerce.cc
    src/game/commerce/option_transfer.cc
    src/game/field/voyage/voyage.cc
    src/game/field/voyage/voyage_data.cc
    src/net/handlers/wvs_context/commerce_handler.cc
    src/net/handlers/wvs_context/commerce_transfer_handler.cc
    src/net/handlers/field/voyage_handler.cc
    src/net/packets/wvs_context/commerce_packet.cc
    src/net/packets/field/voyage_packet.cc
    src/script/binding/commerce_binding.cc
    src/game/skill/voyage/voyage_skill.cc
    src/wz/monster_defense_info.cc
    src/game/field/defense/defense_game.cc
    src/net/packets/field/defense_packet.cc
    src/net/packets/wvs_context/defense_shop_packet.cc
    src/net/handlers/field/defense_handler.cc
    src/net/handlers/field/giant_boss_handler.cc
    src/game/mob/mob_geometry.cc
    src/game/field/mob_attack_guard.cc
    src/game/field/the_seed/the_seed.cc
    src/net/packets/ui_context/user_timer_packet.cc
    src/net/handlers/ui_context/user_timer_handler.cc
    src/script/binding/the_seed_binding.cc
    src/game/field/monster_park/monster_park.cc
    src/script/binding/monster_park_binding.cc
    src/net/packets/wvs_context/tower_rank_packet.cc
    src/net/handlers/wvs_context/tower_rank_handler.cc
    src/world/tower_rank/tower_rank.cc
    src/db/tower_rank_repository.cc
    src/game/mob/escort.cc
    src/game/field/fps_mode/fps_mode.cc
    src/game/field/pool/tagged_object_pool.cc
    src/net/packets/user/fps_mode_packet.cc
    src/net/handlers/user/fps_mode_handler.cc
    src/game/item/lottery_item.cc
    src/net/handlers/user/profession_handler.cc
)
target_include_directories(lonems_core PUBLIC include)
target_link_libraries(lonems_core PUBLIC asio mariadb argon2 Luau.VM Luau.Compiler)
target_link_libraries(lonems_core PRIVATE tomlplusplus)
target_sources(lonems_core PRIVATE
    src/wz/making_skill_recipe_info.cc
    src/game/profession/profession.cc
    src/game/profession/making.cc
    src/game/profession/gather.cc
    src/game/profession/gather_reward.cc
    src/game/field/field_gather.cc
    src/game/field/pool/decomposer_pool.cc
    src/game/field/pool/reactor_pool_gather.cc
    src/user/profession/user_profession.cc
    src/user/inventory/user_bag.cc
    src/user/profession/user_making.cc
    src/user/profession/user_gather.cc
    src/net/packets/user/making_skill_packet.cc
    src/net/packets/user/gather_packet.cc
    src/net/packets/field/decomposer_packet.cc
    src/net/handlers/user/making_skill_handler.cc
    src/net/handlers/field/gather_handler.cc
    src/script/binding/profession_binding.cc
    src/user/inventory/user_inventory.cc
    src/user/inventory/user_item_use.cc
    src/user/inventory/user_item_upgrade.cc
    src/user/inventory/user_potential.cc
    src/user/inventory/user_nebulite.cc
    src/user/inventory/user_soul_weapon.cc
    src/user/inventory/user_trunk.cc
    src/user/inventory/user_shop.cc
    src/user/inventory/user_monster_book.cc
    src/user/stat/user_stat.cc
    src/user/stat/user_stat_derived.cc
    src/user/stat/user_buffs.cc
    src/user/stat/user_inner_ability.cc
    src/user/combat/user_combat.cc
    src/user/combat/user_combat_damaged.cc
    src/user/combat/user_force_atom.cc
    src/user/combat/user_skills.cc
    src/user/combat/user_town_portal.cc
    src/user/companion/user_pets.cc
    src/user/companion/user_summoned.cc
    src/user/companion/user_familiars.cc
    src/user/companion/user_android.cc
    src/user/companion/user_companion.cc
    src/user/social/user_party.cc
    src/user/social/user_guild.cc
    src/user/social/user_friends.cc
    src/user/social/user_mini_room.cc
    src/user/quest/user_quests.cc
    src/user/script/user_conversation.cc
    src/user/look/user_look.cc
    src/user/migration/user_save.cc
    src/user/migration/user_migration.cc
    src/user/anti_macro/user_anti_macro.cc
    src/user/field/user_rune_stone.cc
    src/game/donor/donor.cc
    src/game/donor/skills.cc
    src/game/donor/clone_item.cc
    src/script/binding/agent_w_binding.cc
    src/script/binding/bo_binding.cc
    src/script/binding/donor_binding.cc
    src/script/binding/vega_binding.cc
    src/server/channel/user_rename.cc
    src/server/channel/black_list.cc
    src/user/inventory/vega.cc
    src/net/handlers/wvs_context/item_mixer_handler.cc
    src/user/inventory/user_item_mixer.cc
)
target_compile_definitions(lonems_core PRIVATE
    LONEMS_WZ_DIR="${CMAKE_SOURCE_DIR}/src/wz/xml"
    LONEMS_WZ_CACHE_DIR="${CMAKE_SOURCE_DIR}/bin"
    LONEMS_SCRIPT_DIR="${CMAKE_SOURCE_DIR}/scripts"
    LONEMS_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
    LONEMS_LOG_DIR="${CMAKE_SOURCE_DIR}/logs"
)
# Star Planet: spine
target_sources(lonems_core PRIVATE
    src/db/star_planet_repository.cc
    src/game/star_planet/star_planet.cc
    src/game/star_planet/star_planet_data.cc
    src/net/packets/user/star_planet_rank_packet.cc
    src/user/star_planet/user_star_planet.cc
)
# Star Planet phase 1: hub
target_sources(lonems_core PRIVATE
    src/net/handlers/user/run_script_handler.cc
    src/script/binding/star_planet_binding.cc
    src/server/channel/star_planet_hub.cc
)
# Star Planet phase 2: service
target_sources(lonems_core PRIVATE
    src/world/star_planet/star_planet_service.cc
    src/server/star_planet_library.cc
    src/net/packets/wvs_context/star_planet_packet.cc
    src/net/handlers/star_planet/star_planet_handler.cc
    src/server/channel/star_planet_channel.cc
)
# Star Planet phase 3: matching and Speed RPS
target_sources(lonems_core PRIVATE
    src/server/channel/star_planet_matching.cc
    src/game/field/star_planet/star_planet_run.cc
    src/game/field/star_planet/star_planet_rps.cc
    src/net/packets/field/star_planet_matching_packet.cc
    src/net/packets/field/star_planet_rps_packet.cc
    src/net/packets/wvs_context/star_planet_result_packet.cc
)
# Star Planet phase 4: Typing Defense
target_sources(lonems_core PRIVATE
    src/game/field/star_planet/typing_game.cc
    src/net/packets/field/typing_game_packet.cc
)
# Star Planet phase 5: Star Step
target_sources(lonems_core PRIVATE
    src/game/field/star_planet/rhythm_game_jp.cc
    src/net/packets/field/rhythm_game_jp_packet.cc
)
# Star Planet phase 6: board games and One Card
target_sources(lonems_core PRIVATE
    src/game/field/star_planet/board_game_run.cc
    src/game/mini_room/board_game/one_card.cc
    src/net/packets/mini_room/board_game_packet.cc
    src/game/mini_room/board_game/board_game_room.cc
)
# Star Planet phase 7: Yut
target_sources(lonems_core PRIVATE
    src/game/mini_room/board_game/multi_yut_game.cc
)
# Star Planet phase 8: Monsteropoly
target_sources(lonems_core PRIVATE
    src/game/mini_room/board_game/tenth_anni_board_game.cc
    src/wz/tenth_board_game_info.cc
)
# Star Planet phase 9: rewards and services
target_sources(lonems_core PRIVATE
    src/wz/star_planet_info.cc
    src/game/field/star_planet/screen_board.cc
    src/game/character/packed_character_look.cc
    src/game/star_planet/star_planet_rewards.cc
    src/user/star_planet/user_star_planet_rewards.cc
    src/net/packets/field/screen_board_packet.cc
    src/net/packets/wvs_context/trend_shop_packet.cc
    src/script/binding/star_planet_reward_binding.cc
)
# Star Planet phase 10: Star friends
target_sources(lonems_core PRIVATE
    src/net/packets/wvs_context/star_friend_packet.cc
    src/net/handlers/wvs_context/star_friend_handler.cc
    src/world/friends/star_friend.cc
    src/world/friends/star_friend_service.cc
    src/server/channel/star_friend_channel.cc
)
# Star Planet phase 11: world events
target_sources(lonems_core PRIVATE
    src/game/field/star_planet/world_event.cc
    src/net/packets/field/field_state_packet.cc
    src/server/channel/star_planet_world_events.cc
    src/script/binding/star_planet_world_event_binding.cc
)
# CalcDamage matches the client's x87 doubles only without fused multiply-adds
set_source_files_properties(src/game/combat/calc_damage/attack_post_step.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/calc_damage/calc_damage.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/calc_damage/calc_damage_magic.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/calc_damage/calc_damage_max.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/calc_damage/calc_damage_physical.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/calc_damage/calc_damage_mob.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/calc_damage/calc_damage_summon.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/combat/summoned_damage_replay.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
set_source_files_properties(src/game/stat/real_equip.cc PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
file(GLOB LONEMS_MOB_BEHAVIOR_SOURCES CONFIGURE_DEPENDS src/game/mob/behavior/*.cc)
if (LONEMS_MOB_BEHAVIOR_SOURCES)
    target_sources(lonems_core PRIVATE ${LONEMS_MOB_BEHAVIOR_SOURCES})
endif()
file(GLOB_RECURSE LONEMS_ENCOUNTER_SOURCES CONFIGURE_DEPENDS src/game/field/encounter/*.cc)
target_sources(lonems_core PRIVATE ${LONEMS_ENCOUNTER_SOURCES})
file(GLOB LONEMS_PARTY_QUEST_SOURCES CONFIGURE_DEPENDS src/game/field/party_quest/*.cc)
target_sources(lonems_core PRIVATE ${LONEMS_PARTY_QUEST_SOURCES})
file(GLOB LONEMS_DAMAGE_BRANCH_SOURCES CONFIGURE_DEPENDS src/game/combat/calc_damage/branch/*.cc)
if (LONEMS_DAMAGE_BRANCH_SOURCES)
    target_sources(lonems_core PRIVATE ${LONEMS_DAMAGE_BRANCH_SOURCES})
    set_source_files_properties(${LONEMS_DAMAGE_BRANCH_SOURCES} PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
target_compile_options(lonems_core PUBLIC
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)
if (MINGW)
    target_compile_options(lonems_core PUBLIC -Wa,-mbig-obj)
endif()

option(LONEMS_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if (LONEMS_SANITIZE)
    target_compile_options(lonems_core PUBLIC
        $<$<CXX_COMPILER_ID:GNU,Clang>:-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all>
    )
    target_link_options(lonems_core PUBLIC
        $<$<CXX_COMPILER_ID:GNU,Clang>:-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all>
    )
endif ()

option(LONEMS_TESTKIT "Build the local test kit when testkit/ is present" OFF)
if (LONEMS_TESTKIT AND EXISTS "${CMAKE_SOURCE_DIR}/testkit/testkit_commands.cc")
    file(GLOB LONEMS_TESTKIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/testkit/*.cc")
    target_sources(lonems_core PRIVATE ${LONEMS_TESTKIT_SOURCES})
    set_source_files_properties(${LONEMS_TESTKIT_SOURCES} PROPERTIES
        COMPILE_DEFINITIONS "LONEMS_TESTKIT_DIR=\"${CMAKE_SOURCE_DIR}/testkit\"")
endif ()

option(LONEMS_UNITY "Compile lonems_core in unity batches" ON)
set(LONEMS_UNITY_BATCH_SIZE 8 CACHE STRING "Source files per lonems_core unity batch")
if (LONEMS_UNITY)
    set_target_properties(lonems_core PROPERTIES
        UNITY_BUILD ON
        UNITY_BUILD_BATCH_SIZE ${LONEMS_UNITY_BATCH_SIZE}
    )
    # A batch includes each .cc like a header, so GCC flags its file-local types
    target_compile_options(lonems_core PRIVATE $<$<CXX_COMPILER_ID:GNU>:-Wno-subobject-linkage>)
endif ()

add_executable(LoneMS src/main.cc)
target_link_libraries(LoneMS PRIVATE lonems_core)

option(LONEMS_BUILD_E2E "Build the E2E test executables when e2e/ is present" ON)
if (LONEMS_BUILD_E2E AND EXISTS "${CMAKE_SOURCE_DIR}/e2e/handshake_e2e.cc")
    add_executable(LoneMSHandshakeE2E e2e/handshake_e2e.cc)
    target_link_libraries(LoneMSHandshakeE2E PRIVATE lonems_core)

    add_executable(LoneMSLoginE2E e2e/login_e2e.cc)
    target_link_libraries(LoneMSLoginE2E PRIVATE lonems_core)

    add_executable(LoneMSSocketE2E e2e/socket_e2e.cc)
    target_link_libraries(LoneMSSocketE2E PRIVATE lonems_core)

    add_executable(LoneMSWzE2E e2e/wz_e2e.cc)
    target_link_libraries(LoneMSWzE2E PRIVATE lonems_core)
    target_compile_definitions(LoneMSWzE2E PRIVATE
        LONEMS_WZ_DIR="${CMAKE_SOURCE_DIR}/src/wz/xml"
        LONEMS_WZ_CACHE_DIR="${CMAKE_SOURCE_DIR}/bin"
    )

    add_executable(LoneMSScriptE2E e2e/script_e2e.cc)
    target_link_libraries(LoneMSScriptE2E PRIVATE lonems_core)
    target_compile_definitions(LoneMSScriptE2E PRIVATE LONEMS_E2E_SCRIPT_DIR="${CMAKE_SOURCE_DIR}/e2e/scripts")

    add_executable(LoneMSDatabaseE2E e2e/database_e2e.cc)
    target_link_libraries(LoneMSDatabaseE2E PRIVATE lonems_core)
    target_compile_definitions(LoneMSDatabaseE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")

    add_executable(LoneMSCharacterInfoE2E e2e/character_info_e2e.cc)
    target_link_libraries(LoneMSCharacterInfoE2E PRIVATE lonems_core)

    add_executable(LoneMSInventoryE2E e2e/inventory_e2e.cc)
    target_link_libraries(LoneMSInventoryE2E PRIVATE lonems_core)
    target_compile_definitions(LoneMSInventoryE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    add_executable(LoneMSQuestE2E e2e/quest_e2e.cc)
    target_link_libraries(LoneMSQuestE2E PRIVATE lonems_core)

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/event_list_e2e.cc")
        add_executable(LoneMSEventListE2E e2e/event_list_e2e.cc)
        target_link_libraries(LoneMSEventListE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSEventListE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/character_card_e2e.cc")
        add_executable(LoneMSCharacterCardE2E e2e/character_card_e2e.cc)
        target_link_libraries(LoneMSCharacterCardE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSCharacterCardE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/blessing_e2e.cc")
        add_executable(LoneMSBlessingE2E e2e/blessing_e2e.cc)
        target_link_libraries(LoneMSBlessingE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSBlessingE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/quick_move_e2e.cc")
        add_executable(LoneMSQuickMoveE2E e2e/quick_move_e2e.cc)
        target_link_libraries(LoneMSQuickMoveE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSQuickMoveE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
        add_executable(LoneMSGuildE2E e2e/guild_e2e.cc)
        target_link_libraries(LoneMSGuildE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSGuildE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
        add_executable(LoneMSAllianceE2E e2e/alliance_e2e.cc)
        target_link_libraries(LoneMSAllianceE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSAllianceE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
        add_executable(LoneMSChatE2E e2e/chat_e2e.cc)
        target_link_libraries(LoneMSChatE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSChatE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/skill_e2e.cc")
        add_executable(LoneMSSkillE2E e2e/skill_e2e.cc)
        target_link_libraries(LoneMSSkillE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSSkillE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/stat_e2e.cc")
        add_executable(LoneMSStatE2E e2e/stat_e2e.cc)
        target_link_libraries(LoneMSStatE2E PRIVATE lonems_core)
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/reward_box_e2e.cc")
        add_executable(LoneMSRewardBoxE2E e2e/reward_box_e2e.cc)
        target_link_libraries(LoneMSRewardBoxE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSRewardBoxE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
        add_executable(LoneMSMobE2E e2e/mob_e2e.cc)
        target_link_libraries(LoneMSMobE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSMobE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/spawn_e2e.cc")
        add_executable(LoneMSSpawnE2E e2e/spawn_e2e.cc)
        target_link_libraries(LoneMSSpawnE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSSpawnE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/reward_e2e.cc")
        add_executable(LoneMSRewardE2E e2e/reward_e2e.cc)
        target_link_libraries(LoneMSRewardE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSRewardE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql" LONEMS_E2E_REWARD_DIR="${CMAKE_SOURCE_DIR}/e2e/rewards")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/shop_e2e.cc")
        add_executable(LoneMSShopE2E e2e/shop_e2e.cc)
        target_link_libraries(LoneMSShopE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSShopE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql" LONEMS_E2E_SHOP_DIR="${CMAKE_SOURCE_DIR}/e2e/shops" LONEMS_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/cash_shop_e2e.cc")
        add_executable(LoneMSCashShopE2E e2e/cash_shop_e2e.cc)
        target_link_libraries(LoneMSCashShopE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSCashShopE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql" LONEMS_E2E_CASH_SHOP_DIR="${CMAKE_SOURCE_DIR}/e2e/cash_shop")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/field_data_e2e.cc")
        add_executable(LoneMSFieldDataE2E e2e/field_data_e2e.cc)
        target_link_libraries(LoneMSFieldDataE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSFieldDataE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql" LONEMS_E2E_FIELD_DIR="${CMAKE_SOURCE_DIR}/e2e/fields")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/instance_e2e.cc")
        add_executable(LoneMSInstanceE2E e2e/instance_e2e.cc)
        target_link_libraries(LoneMSInstanceE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSInstanceE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql" LONEMS_SCRIPT_SOURCE="${CMAKE_SOURCE_DIR}/scripts")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/boss_e2e.cc")
        add_executable(LoneMSBossE2E e2e/boss_e2e.cc)
        target_link_libraries(LoneMSBossE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSBossE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql" LONEMS_SCRIPT_SOURCE="${CMAKE_SOURCE_DIR}/scripts")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/help_e2e.cc")
        add_executable(LoneMSHelpE2E e2e/help_e2e.cc)
        target_link_libraries(LoneMSHelpE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSHelpE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/summon_e2e.cc")
        add_executable(LoneMSSummonE2E e2e/summon_e2e.cc)
        target_link_libraries(LoneMSSummonE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSSummonE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/dark_knight_e2e.cc")
        add_executable(LoneMSDarkKnightE2E e2e/dark_knight_e2e.cc)
        target_link_libraries(LoneMSDarkKnightE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSDarkKnightE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/attack_layout_e2e.cc")
        add_executable(LoneMSAttackLayoutE2E e2e/attack_layout_e2e.cc)
        target_link_libraries(LoneMSAttackLayoutE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSAttackLayoutE2E PRIVATE LONEMS_SCHEMA_FILE="${CMAKE_SOURCE_DIR}/sql/lonems.sql")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/calc_damage_corpus_e2e.cc")
        add_executable(LoneMSCalcDamageCorpusE2E e2e/calc_damage_corpus_e2e.cc)
        target_link_libraries(LoneMSCalcDamageCorpusE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSCalcDamageCorpusE2E PRIVATE LONEMS_E2E_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/calc_damage_mob_e2e.cc")
        add_executable(LoneMSCalcDamageMobE2E e2e/calc_damage_mob_e2e.cc)
        target_link_libraries(LoneMSCalcDamageMobE2E PRIVATE lonems_core)
        target_compile_definitions(LoneMSCalcDamageMobE2E PRIVATE LONEMS_E2E_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    endif ()
    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/calc_damage_magic_e2e.cc")
        add_executable(LoneMSCalcDamageMagicE2E e2e/calc_damage_magic_e2e.cc)
        target_link_libraries(LoneMSCalcDamageMagicE2E PRIVATE lonems_core)
    endif ()

    if (EXISTS "${CMAKE_SOURCE_DIR}/e2e/soak_e2e.cc")
        add_executable(LoneMSSoakE2E e2e/soak_e2e.cc)
        target_link_libraries(LoneMSSoakE2E PRIVATE lonems_core)
    endif ()
    if (WIN32 AND EXISTS "${CMAKE_SOURCE_DIR}/e2e/sampler.cc")
        add_executable(LoneMSSampler e2e/sampler.cc)
        target_link_libraries(LoneMSSampler PRIVATE dbghelp)
    endif ()
    add_custom_target(lonems_e2e)
    get_directory_property(lonems_targets BUILDSYSTEM_TARGETS)
    foreach (lonems_target IN LISTS lonems_targets)
        if (lonems_target MATCHES "^LoneMS.+E2E$")
            target_sources(${lonems_target} PRIVATE e2e/loopback_listen.cc)
            set_target_properties(${lonems_target} PROPERTIES EXCLUDE_FROM_ALL TRUE)
            add_dependencies(lonems_e2e ${lonems_target})
        endif ()
    endforeach ()
endif ()

if (MINGW)
    get_filename_component(MINGW_BIN_DIR ${CMAKE_CXX_COMPILER} DIRECTORY)
    file(GLOB MINGW_RUNTIME_DLLS
        ${MINGW_BIN_DIR}/libstdc++-6.dll
        ${MINGW_BIN_DIR}/libgcc_s_seh-1.dll
        ${MINGW_BIN_DIR}/libwinpthread-1.dll
    )
    add_custom_command(TARGET LoneMS POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MINGW_RUNTIME_DLLS} $<TARGET_FILE_DIR:LoneMS>
    )
endif ()

if (WIN32)
    get_filename_component(MARIADB_LIBRARY_DIR ${MARIADB_LIBRARY} DIRECTORY)
    find_file(MARIADB_DLL libmariadb.dll HINTS ${MARIADB_LIBRARY_DIR} ${MARIADB_LIBRARY_DIR}/../bin NO_DEFAULT_PATH)
    if (MARIADB_DLL)
        add_custom_command(TARGET LoneMS POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MARIADB_DLL} $<TARGET_FILE_DIR:LoneMS>
        )
    endif ()
endif ()
