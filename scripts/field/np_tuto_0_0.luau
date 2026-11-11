--!strict
-- Space Station Hectare 1 (552000010): Burke calls the Jett over, then the walk to node 1
local tutorial = require("lib/jett_tutorial")

-- Burke waits past node 1 (-166) by the out00 door (-444), facing the player on the floor at y -120
local burkeX, burkeY = -300, -120

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.isCompleted(user, tutorial.quest.defeatTheGuards) then
	user:warp(tutorial.field.keyKeepersRoom)
end
tutorial.enterSolo(user, field.id, tutorial.event.hectare1)
tutorial.applyForcedStats(user)
tutorial.teachTutorialSkills(user)
tutorial.ensureStarted(user, tutorial.quest.defeatTheGuards)
local burke = tutorial.placeNpc(field, tutorial.npc.burke, burkeX, burkeY, true)
if field:mobCount(tutorial.mob.guard) > 0 or user:quest(tutorial.quest.defeatTheGuards):canComplete() then
	return
end
tutorial.beginWalk(user)
user:forcedInput("none")
tutorial.npcBalloon(user, burke, tutorial.balloonImage.comeHereQuickly)
user:forcedInput("left")
