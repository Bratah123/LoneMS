--!strict
-- Space Station Hectare 2 (552000022): Covering the Screen (53246) begins, then the walk to Burke at node 0
local tutorial = require("lib/jett_tutorial")

-- Burke waits right of node 0 (-319), facing the player on the floor at y -120
local burkeX, burkeY = -170, -120

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.isCompleted(user, tutorial.quest.coveringTheScreen) then
	user:warp(tutorial.field.hectare2)
end
tutorial.applyForcedStats(user)
tutorial.ensureStarted(user, tutorial.quest.coveringTheScreen)
tutorial.placeNpc(field, tutorial.npc.burke, burkeX, burkeY, false)
tutorial.beginWalk(user)
user:forcedInput("right")
