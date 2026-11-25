--!strict
-- 1 vs 100 RPS last player 43717, start script, Floppy (1540102)
local worldEvent = require("lib/star_planet_world_event")

worldEvent.givePrize(npc, user, worldEvent.kind.rps)
