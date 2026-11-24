--!strict
-- Wu Yang (2094001): freed in 925100500 he leads the party on, in 925100600 he rewards each member once
local lordPirate = require("lib/lord_pirate")
local partyQuest = require("lib/party_quest")

local field = lordPirate.field

local run = user.partyQuest
if run == nil then
	npc:sayOk("Thank you so much for saving me.")
	return
end

if user.fieldId == field.step4 then
	local choice = partyQuest.askMenuWithQuit(
		npc,
		user,
		"I have been saved thanks to your efforts! Thank you, guys!",
		{ "Move to the reward room" }
	)
	if choice == 0 then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("leave")
		end
	end
elseif user.fieldId == field.reward then
	local rewarded = run.state.rewarded
	if rewarded ~= nil and rewarded[user.id] == true then
		partyQuest.askQuit(npc, user, "You already have my thanks. Shall we all leave the ship now?")
		return
	end
	run:signal("reward")
	partyQuest.sayWithQuit(
		npc,
		user,
		"Please take this as a token of my gratitude. Finally the Bellflowers can escape the grasp of Lord Pirate. Talk to me again when you are ready to leave."
	)
else
	partyQuest.sayWithQuit(npc, user, "Thank you so much for saving me.")
end
