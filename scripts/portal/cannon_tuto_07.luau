--!strict
-- Rocket Start (912060200) cannon_tuto_07 (pt 9, on the spawn point): the loaded cannon, and the walk into it
local cannoneer = require("lib/cannoneer")
local direction = require("lib/direction")

local cannonBallX, cannonBallY = -51, -97

if not cannoneer.isStarted(user, cannoneer.quest.greatEscape) then
	return
end
if user.instanceId == cannoneer.kSharedInstance then
	direction.finish(user)
	cannoneer.launchCannon(user)
end
local field = user.field
cannoneer.beginWalk(user)
if field:findNpc(cannoneer.npc.cannonBallFired) == 0 then
	field:spawnNpc(cannoneer.npc.cannonBallFired, cannonBallX, cannonBallY)
end
user:forcedInput("none")
user:forcedInput("right")
