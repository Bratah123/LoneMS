--!strict
-- Guon (2094002) on Lord Pirate's ship: each stage's hint, the mark hand-in, quit, and the way back from the exit ship
local lordPirate = require("lib/lord_pirate")
local partyQuest = require("lib/party_quest")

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
	partyQuest.sayWithQuit(
		npc,
		user,
		"Lord Pirate's minions guard the way to the ship. Open every box and defeat every one of them, the ones hiding in the boxes too!"
	)
elseif fieldId == field.step2 then
	local state = run.state
	local phase = lordPirate.markPhases[state.phase or 1]
	if phase == nil then
		partyQuest.sayWithQuit(npc, user, "You have brought me every mark. Let us go on!")
		return
	end
	local needed = lordPirate.marksPerPhase - (state.marks or 0)
	local held = user:itemCount(phase.mark)
	if held > 0 then
		local choice = partyQuest.askMenuWithQuit(
			npc,
			user,
			`Bring me #b{needed} #t{phase.mark}#s#k.`,
			{ `Hand in #t{phase.mark}#s` }
		)
		if choice ~= 0 then
			return
		end
		local after = user.partyQuest
		if after == nil or user.fieldId ~= field.step2 then
			return
		end
		after:signal("marks")
		local left = needed - math.min(held, needed)
		if left > 0 then
			npc:sayOk(`Thank you! Bring me #b{left}# more #t{phase.mark}#s#k.`)
			return
		end
		local upcoming = lordPirate.markPhases[(state.phase or 1) + 1]
		if upcoming == nil then
			npc:sayOk("Excellent! You have brought me every mark. Now let us go!")
			return
		end
		npc:sayOk(
			`Excellent! Now hunt me {lordPirate.marksPerPhase} {upcoming.medal} Medals. Defeat #o{upcoming.mob}# and bring me #b{lordPirate.marksPerPhase} #t{upcoming.mark}#s#k.`
		)
		return
	end
	partyQuest.sayWithQuit(npc, user, `Defeat #o{phase.mob}# and bring me #b{needed} #t{phase.mark}#s#k.`)
elseif fieldId == field.step3 then
	partyQuest.sayWithQuit(
		npc,
		user,
		"These are the sources of the ship's power. We must seal it by using the Old Metal Keys on the doors!"
	)
elseif fieldId == field.step4 then
	partyQuest.sayWithQuit(npc, user, "Lord Pirate holds Wu Yang captive. Defeat him and set Wu Yang free!")
else
	partyQuest.sayWithQuit(npc, user, "I sincerely hope Wu Yang is all right.")
end
