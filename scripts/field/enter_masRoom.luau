--!strict
-- Nearby Edelstein Park Fountain 2 (931050110): Mastema, an Npc.wz hide NPC, shows herself to a Demon Slayer or Avenger
local demon = require("lib/demon")

if demon.isDemon(user) then
	demon.showMastema(user, demon.npc.mastema)
end
