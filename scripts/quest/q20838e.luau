--!strict
-- Certified Knight (20838) end, Kia (1102104): 3 Proofs of Exam for a chair of her own design
local tutorial = require("lib/cygnus_tutorial")

local chair = tutorial.item.noblesseChair

npc:sayNext("Let me see your #t4033670#?")
if not user:canHold(chair) then
	npc:sayOk("Hey, your Set-up inventory is full! Make some room, I've got something for you.")
	return
end
if not quest:complete() then
	return
end
user:gainItem(chair)
npc:sayOk("Not bad, not bad. I'm gonna give you something of my own design. You can hit #bX#k to use it.")
