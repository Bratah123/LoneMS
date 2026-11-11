--!strict
-- Node 1 of the Black Barrier Cave (552000074): once Power Up (53253) runs, ends Tracking Down the Sender (53251) and leaves for Leafre
local direction = require("lib/direction")
local jett = require("lib/jett")

local tracking = user:quest(jett.quest.trackingSender)
if tracking.state ~= jett.kStarted then
	direction.finish(user)
	return
end
if user:questState(jett.quest.powerUp) == jett.kNotStarted then
	user:forcedInput("right")
	return
end
user:forcedInput("none")
direction.talk(user, {
	{ player = true, text = "(Burke is holding the barrier open with the last of his strength. Looks like even he was just a pawn...)" },
})
if not tracking:complete() and not tracking:forceComplete() then
	log(`[Jett] character {user.id} could not complete quest {jett.quest.trackingSender}`)
end
direction.finish(user)
user:warp(jett.field.leafre)
