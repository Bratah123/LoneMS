--!strict
-- Node 0 of the Key Keeper's Room (552000021): Burke on the comms, then the Key Keeper appears
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

local burke = tutorial.npc.burke
user:forcedInput("none")
tutorial.talk(user, {
	tutorial.me("So this is where they keep the Master Key. It's quiet... Too quiet."),
	tutorial.by(burke, "Careful, partner. The Key Keeper is in there with you, and it's a lot tougher than those guards."),
	tutorial.by(burke, "Take it down and pull the Master Key out of the container by the wall. I'll be watching the corridor."),
})
tutorial.spawnKeyKeeper(user, field)
direction.finish(user)
