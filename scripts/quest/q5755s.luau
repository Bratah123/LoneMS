--!strict
-- Return to Spaceship (5755), start script, Abbes (9201271)
local jett = require("lib/jett")

if not jett.isJett(user) then
	return
end
jett.offerReturnToSpaceship(npc, user, quest)
