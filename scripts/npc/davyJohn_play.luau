--!strict
-- Guon (2094002) on Lord Pirate's ship: each stage's hint, the mark hand-in, and the way back from the exit ship
local lordPirate = require("lib/lord_pirate")

local field = lordPirate.field

local run = user.partyQuest
if run == nil then
	if user.fieldId ~= field.exit then
		npc:sayOk("I sincerely hope Wu Yang is all right.")
		return
	end
	if npc:askYesNo("Shall I take you back to Spiegelmann's Guest House?") then
		user:warp(field.guestHouse)
	end
	return
end

local fieldId = user.fieldId
if fieldId == field.step1 then
	npc:sayOk(
		"Lord Pirate's minions guard the way to the ship. Defeat every one of them! The boxes hide even more of them, so open them only when you are ready."
	)
elseif fieldId == field.step2 then
	local state = run.state
	local phase = lordPirate.markPhases[state.phase or 1]
	if phase == nil then
		npc:sayOk("You have brought me every mark. Let us go on!")
		return
	end
	local needed = lordPirate.marksPerPhase - (state.marks or 0)
	if user:itemCount(phase.mark) > 0 then
		run:signal("marks")
		npc:sayOk(`Let me see your #t{phase.mark}#s. I needed {needed} more of them.`)
		return
	end
	npc:sayOk(`Defeat #o{phase.mob}# and bring me #b{needed} #t{phase.mark}#s#k.`)
elseif fieldId == field.step3 then
	npc:sayOk("These are the sources of the ship's power. We must seal it by using the Old Metal Keys on the doors!")
elseif fieldId == field.step4 then
	npc:sayOk("Lord Pirate holds Wu Yang captive. Defeat him and set Wu Yang free!")
else
	npc:sayOk("I sincerely hope Wu Yang is all right.")
end
