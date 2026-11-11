--!strict
-- Baroq (9270090), Black Barrier Cave (552000074): Baroq's Bunny Battlers (53252) without the bulb
local jett = require("lib/jett")

local bunnies = user:quest(jett.quest.bunnyBattlers)
if bunnies.state == jett.kStarted then
	jett.finishBunnyBattlers(npc, user, bunnies)
	return
end
npc:sayOk("Burke's little stray... You won't get past my Bunny Battlers!")
