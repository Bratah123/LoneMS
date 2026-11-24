--!strict
-- Ellin (2133001) inside the Forest of Poison Haze stages: hints, maze clear, capture marbles, reward exit and quit
local partyQuest = require("lib/party_quest")
local poisonHaze = require("lib/poison_haze")

local field = poisonHaze.field
local item = poisonHaze.item
local rules = poisonHaze.rules

local run = user.partyQuest
if run == nil then
	if npc:askYesNo("The poison haze is too thick to stay here. Shall I take you back to Spiegelmann's Guest House?") then
		user:warp(field.guestHouse)
	end
	return
end

local fieldId = user.fieldId
if fieldId == field.entrance then
	partyQuest.sayWithQuit(npc, user, "The poison haze is spreading fast. Head through the portal ahead to enter the forest.")
elseif fieldId == field.trees then
	partyQuest.sayWithQuit(npc, user, "Defeat every Poisoned Lord Tree in this clearing to open the way deeper into the forest.")
elseif fieldId == field.puddle then
	partyQuest.sayWithQuit(
		npc,
		user,
		"Collect Concentrated Poison from the Poisoned Stone Bugs, purify it at the water puddle into Diluted Poison, and use it four times to break the spine."
	)
elseif fieldId == field.maze then
	local choice = partyQuest.askMenuWithQuit(
		npc,
		user,
		"You found me! The rest of the forest is beyond.",
		{ "Move to the next stage" }
	)
	if choice == 0 then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("maze")
		end
	end
elseif fieldId == field.capture then
	local state = run.state
	if state.sprightsDone == true then
		partyQuest.sayWithQuit(npc, user, "The Sprite has come to guide you. Speak to it to go on.")
		return
	end
	local handed: number = state.marbles or 0
	local choice = partyQuest.askMenuWithQuit(
		npc,
		user,
		`Weaken the Poisoned Sprights below 70% HP and capture them with Purification Marbles. Monster Marbles handed in: #b{handed} / {rules.marblesGoal}#k.`,
		{ "Get Purification Marbles", "Hand in Monster Marbles" }
	)
	if choice == nil then
		return
	end
	local after = user.partyQuest
	if after == nil or user.fieldId ~= field.capture then
		return
	end
	if after.state.sprightsDone == true then
		npc:sayOk("The Sprite has come to guide you. Speak to it to go on.")
		return
	end
	if choice == 0 then
		if user:itemCount(item.purificationMarble) > 0 then
			npc:sayOk("You still have Purification Marbles.")
			return
		end
		after:signal("purify")
		npc:sayOk(
			`Here are {rules.purificationGrant} Purification Marbles. Weaken the Poisoned Sprights before capturing them.`
		)
	elseif choice == 1 then
		if user:itemCount(item.monsterMarble) <= 0 then
			npc:sayOk("You have no Monster Marbles to hand in. Capture weakened Poisoned Sprights first.")
			return
		end
		after:signal("marbles")
		npc:sayOk("Thank you! Let me count the Monster Marbles you brought.")
	end
elseif fieldId == field.boss then
	local state = run.state
	if state.golemDown == true then
		partyQuest.sayWithQuit(npc, user, "The forest is free of poison! Head through the portal on the right.")
	elseif state.golemSpawned == true then
		partyQuest.sayWithQuit(npc, user, "Defeat the Poison Golem and purge the poison from this forest!")
	else
		partyQuest.sayWithQuit(npc, user, "Place the Purple Stone of Magic on the altar to face what poisons the forest.")
	end
elseif fieldId == field.reward then
	local choice = partyQuest.askMenuWithQuit(
		npc,
		user,
		"Thank you for saving the forest! Let us head to the exit.",
		{ "Go to the exit" }
	)
	if choice == 0 then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("leave")
		end
	end
else
	partyQuest.sayWithQuit(npc, user, "Stay on your guard while the poison haze lingers.")
end
