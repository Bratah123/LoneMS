--!strict
-- Baroq (9270090), Black Barrier Cave (552000074): Baroq's Bunny Battlers (53252) without the bulb
local jett = require("lib/jett")

local bunnies = user:quest(jett.quest.bunnyBattlers)
if bunnies.state == jett.kStarted then
	jett.finishBunnyBattlers(npc, user, bunnies)
	return
end
-- A closed farewell skipped the walk, and the cave has no exit but Burke's node
if bunnies.state == jett.kCompleted and jett.isStarted(user, jett.quest.trackingSender)
	and user:questState(jett.quest.powerUp) == jett.kNotStarted
then
	npc:sayOk("Fine! Go find your precious Burke. He's past the barrier... if he's still breathing.")
	user.field:removeNpc(user.field:findNpc(jett.npc.baroq))
	jett.walkToBurke(user)
	return
end
npc:sayOk("Burke's little stray... You won't get past my Bunny Battlers!")
