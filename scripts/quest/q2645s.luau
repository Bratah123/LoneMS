--!strict
-- The Shadow Owl (2645), start script, Ryden (1057001): the Blade Master's mount
local dualBlade = require("lib/dual_blade")

npc:sayNext("A Blade Master! Who would have thought the oddball recruit would make it this far? Lady Syl wanted you to have something.")
if not npc:askAccept("This is the #bShadow Owl#k, the symbol of a Dual Blade who has reached the 4th Job Advancement. Will you take it?") then
	npc:sayOk("Too proud to ride an owl? Come back when you change your mind.")
	return
end
if not quest:start() then
	npc:sayOk("You cannot take it right now.")
	return
end
if not user:teachSkill(dualBlade.shadowOwlSkill, 1, 1) then
	quest:forfeit()
	npc:sayOk("The Shadow Owl won't answer to you yet. Come back later.")
	return
end
quest:complete()
npc:sayOk("The Shadow Owl is yours. Look for it in your skill window, and fly with pride.")
