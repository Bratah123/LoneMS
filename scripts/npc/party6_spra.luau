--!strict
-- Sprite (2133004): leads the party out of 930000400 after the marbles, checks or re-issues the Purple Stone of Magic in 930000500, and lets the party quit
local partyQuest = require("lib/party_quest")
local poisonHaze = require("lib/poison_haze")

local field = poisonHaze.field
local item = poisonHaze.item

local run = user.partyQuest
if run == nil then
	npc:sayOk("The forest remembers those who protect it.")
	return
end

local fieldId = user.fieldId
if fieldId == field.capture then
	local choice = partyQuest.askMenuWithQuit(
		npc,
		user,
		"You have purified the Sprights. Let me guide you to the next clearing!",
		{ "Move to the next stage" }
	)
	if choice == 0 then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("next")
		end
	end
elseif fieldId == field.jump then
	if user:hasItem(item.purpleStone) then
		local choice = partyQuest.askMenuWithQuit(
			npc,
			user,
			"You found the Purple Stone of Magic! Follow me to the altar.",
			{ "Go to the altar" }
		)
		if choice == 0 then
			local after = user.partyQuest
			if after ~= nil then
				after:signal("stone")
			end
		end
		return
	end
	if run.state.stoneDropped == true then
		local choice = partyQuest.askMenuWithQuit(
			npc,
			user,
			"Have you found the Purple Stone of Magic?",
			{ "Check for the Purple Stone of Magic" }
		)
		if choice == 0 then
			local after = user.partyQuest
			if after ~= nil then
				after:signal("stone")
			end
		end
		return
	end
	partyQuest.sayWithQuit(npc, user, "Search the boxes up high.")
else
	partyQuest.sayWithQuit(npc, user, "The forest remembers those who protect it.")
end
