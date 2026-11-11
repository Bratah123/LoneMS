--!strict
-- Key Keeper's Room (552000021): Find the Master Key! (53247) begins, then the walk to node 0
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.isCompleted(user, tutorial.quest.findTheMasterKey) then
	user:warp(tutorial.field.hectare2Entrance)
end
tutorial.enterSolo(user, field.id, tutorial.event.keyKeepersRoom)
tutorial.applyForcedStats(user)
tutorial.teachTutorialSkills(user)
tutorial.ensureStarted(user, tutorial.quest.findTheMasterKey)
if field:mobCount(tutorial.mob.keyKeeper) > 0 or user:quest(tutorial.quest.findTheMasterKey):canComplete() then
	return
end
tutorial.beginWalk(user)
user:forcedInput("left")
