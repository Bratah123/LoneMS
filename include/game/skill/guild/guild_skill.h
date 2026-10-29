#ifndef LONEMS_GAME_SKILL_GUILD_GUILD_SKILL_H_
#define LONEMS_GAME_SKILL_GUILD_GUILD_SKILL_H_

#include <chrono>
#include <cstdint>
#include <optional>

#include "net/packets/wvs_context/guild_packet.h"
#include "user/user.h"

namespace lonems::game::skill {

// The guild skills CP 327 type 37 may use, those whose effect is built
[[nodiscard]] bool IsUsableGuildActiveSkill(int32_t skill_id);

// 91001018 / 19 cool down per guild (the SKILLENTRY FILETIME), not per user
[[nodiscard]] bool IsGuildMasterOnlySkill(int32_t skill_id);

// The channel's half of IsUsableGuildSkill 0x171A300 and each skill's own
// rules, before the guild pays. target is the guild mate 91001016 / 17 name
[[nodiscard]] std::optional<net::packets::wvs_context::GuildSkillUseError>
CheckGuildActiveSkill(const user::User& user, int32_t skill_id,
                      const user::User* target,
                      std::chrono::steady_clock::time_point now);

// The guild paid for it. False when its cooltime runs and nothing was set
[[nodiscard]] bool ApplyGuildActiveSkill(
    user::User& user, int32_t skill_id, int32_t level,
    std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_GUILD_GUILD_SKILL_H_
