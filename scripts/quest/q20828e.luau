--!strict
-- Lesson 2 - Physical Training (20828) end, Kimu (1102101) by the flag of the Physical Training Yard (130030102)
local tutorial = require("lib/cygnus_tutorial")

if quest.record ~= tutorial.flagRecord then
	npc:sayOk("You have to touch the flag to finish this test. Don't half-heart it!")
	return
end
npc:sayNext("A knight's gotta be strong, right? I mean, you guys have some really tough missions. So, you ready for your next training session? Kizan's waiting for you in the Drill Hall!")
if not quest:complete() then
	return
end
user:warp(tutorial.field.drillHall, 0)
