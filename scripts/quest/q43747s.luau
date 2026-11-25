--!strict
-- 1 vs 100 RPS last player 43747, start script, Pom Pom (1540100)
local worldEvent = require("lib/star_planet_world_event")

worldEvent.givePrize(npc, user, worldEvent.kind.rps)
