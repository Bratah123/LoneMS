--!strict
-- Abbes (9201271), Spaceship Cockpit (620000000): the start of Return to Spaceship (5755) without the bulb
local jett = require("lib/jett")

local spaceship = user:quest(jett.quest.returnToSpaceship)
if jett.isJett(user) and spaceship.state == jett.kNotStarted and spaceship:canStart() then
	jett.offerReturnToSpaceship(npc, user, spaceship)
	return
end
if spaceship.state == jett.kStarted then
	npc:sayOk(`Go talk to #b#p{jett.npc.kelm}##k. He's the one who rigged the teleporter.`)
	return
end
npc:sayOk("You know, I'm starting to appreciate Maple World's beauty.")
