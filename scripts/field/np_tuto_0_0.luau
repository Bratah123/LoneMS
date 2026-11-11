--!strict
-- Space Station Hectare 1 (552000010): Burke's briefing, the tutorial skills, then the walk to node 1
local tutorial = require("lib/jett_tutorial")

-- Burke waits by the out00 door (-444, -125), facing the player on the floor at y -120
local burkeX, burkeY = -420, -120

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
if field:findNpc(tutorial.npc.burke) == 0 then
	field:spawnNpc(tutorial.npc.burke, burkeX, burkeY, { flip = true })
end
if field:mobCount(tutorial.mob.guard) > 0 or user:quest(tutorial.quest.defeatTheGuards):canComplete() then
	return
end
local burke = tutorial.npc.burke
tutorial.beginWalk(user)
user:forcedInput("none")
tutorial.talk(user, {
	tutorial.by(burke, "We're in. Welcome to Space Station Hectare, partner. Keep your head down and your gun up."),
	tutorial.me("The core is somewhere on this station. Where do we start?"),
	tutorial.by(burke, "Security first. The guards on this deck will sound the alarm the moment they see us, so we take them out before they get the chance."),
	tutorial.by(burke, "Your blaster's tuned for this job. Just keep pulling the trigger. I'll hold the door at the far end."),
})
user:forcedInput("left")
