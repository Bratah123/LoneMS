--!strict
-- The Nightmare (913031001), every entry: the Empress in her dream, then 913031002 in the same copy
local cygnus = require("lib/cygnus_advancement")
local direction = require("lib/direction")

-- How long the knight walks toward the Empress
local walkMs = 1000

if user:questState(cygnus.quest.nightmare) ~= cygnus.kStarted then
	user:warp(cygnus.field.ereve)
end
if user.instanceId == cygnus.kSharedInstance then
	user:createInstance(cygnus.event.nightmare, field.id)
end
direction.begin(user, { lock = false })
direction.talk(user, {
	{ player = true, text = "This must be... Oh! It's the Empress!" },
})
user:forcedInput("right")
user:delay(walkMs)
user:forcedInput("none")
direction.talk(user, {
	{ player = true, text = "What is she staring at?" },
})
direction.finish(user)
user:warp(cygnus.field.nightmareFight)
