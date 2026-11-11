--!strict
-- Kelm (9201270), Spaceship Cockpit (620000000): the end of Return to Spaceship (5755) without the bulb
local jett = require("lib/jett")

local spaceship = user:quest(jett.quest.returnToSpaceship)
if spaceship.state == jett.kStarted and jett.isJett(user) then
	jett.finishReturnToSpaceship(npc, user, spaceship)
	return
end
npc:sayOk("I miss the food on Cerberus. Especially fried salamander on a stick... Mmm...")
