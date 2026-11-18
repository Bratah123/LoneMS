--!strict
-- Wu Yang (2094001): freed in 925100500 he leads the party on, in 925100600 he rewards each member once
local lordPirate = require("lib/lord_pirate")

local field = lordPirate.field

local run = user.partyQuest
if run == nil then
	npc:sayOk("Thank you so much for saving me.")
	return
end

if user.fieldId == field.step4 then
	npc:sayOk("I have been saved thanks to your efforts! Thank you, guys!")
	local after = user.partyQuest
	if after ~= nil then
		after:signal("leave")
	end
elseif user.fieldId == field.reward then
	local rewarded = run.state.rewarded
	if rewarded ~= nil and rewarded[user.id] == true then
		if npc:askYesNo("You already have my thanks. Shall I take you off the ship now?") then
			user:warp(field.exit)
		end
		return
	end
	run:signal("reward")
	npc:sayOk(
		"Please take this as a token of my gratitude. Finally the Bellflowers can escape the grasp of Lord Pirate. Talk to me again when you are ready to leave."
	)
end
