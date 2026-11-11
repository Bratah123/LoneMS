--!strict
-- Node 0 of the Black Barrier Cave (552000074): Burke names the core's hiding place and starts Power Up (53253)
local direction = require("lib/direction")
local jett = require("lib/jett")

-- On the Map.wz floor at y 55, at the barrier's right end
local burkeX, burkeY = 950, 55

local burke = jett.npc.burke

if not jett.isStarted(user, jett.quest.trackingSender) or not jett.isCompleted(user, jett.quest.bunnyBattlers) then
	direction.finish(user)
	return
end
local powerUp = user:quest(jett.quest.powerUp)
if powerUp.state == jett.kNotStarted then
	user:forcedInput("none")
	if field:findNpc(burke) == 0 then
		field:spawnNpc(burke, burkeX, burkeY)
	end
	direction.talk(user, {
		{ speaker = burke, text = "You... came. Good. I don't have much time." },
		{ player = true, text = "Burke! Where is my core?!" },
		{ speaker = burke, text = "The Black Wings wanted the king dead and the core in their hands. I did their dirty work... but the core wakes only for your family's blood. They would have killed you for it." },
		{ speaker = burke, text = `I hid it on the #b#m{jett.field.steepHill}##k in Leafre. Take it before they do. I'll hold this barrier open... now go!` },
	})
	if not powerUp:forceStart(burke) then
		log(`[Jett] character {user.id} could not start quest {jett.quest.powerUp}`)
	end
end
direction.begin(user, { lock = false })
user:forcedInput("left")
