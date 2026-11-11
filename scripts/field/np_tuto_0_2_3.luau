--!strict
-- Space Station Hectare 2 (552000022): Covering the Screen (53246) begins, then the walk to node 0
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.isCompleted(user, tutorial.quest.coveringTheScreen) then
	user:warp(tutorial.field.hectare2)
end
tutorial.applyForcedStats(user)
tutorial.ensureStarted(user, tutorial.quest.coveringTheScreen)
tutorial.beginWalk(user)
user:forcedInput("right")
