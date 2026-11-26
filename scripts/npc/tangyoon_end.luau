--!strict
-- Tangyoon (1097001) in the cauldron and the two Kitchen Exits: the recipe window again, the reward claim and the way out
local tangyoon = require("lib/tangyoon")

local field = tangyoon.field

local function askLeave(prompt: string)
	if npc:askYesNo(prompt) then
		user:leaveInstance()
	end
end

local run = user.partyQuest
if run == nil then
	if user.fieldId ~= field.kitchen and npc:askYesNo("The cooking is over. Shall I show you out of my kitchen?") then
		user:warp(field.kitchen)
		return
	end
	npc:sayOk("Mmm, what should I cook next?")
	return
end

local state = run.state
if user.fieldId == field.cauldron then
	local choices = { "Leave the kitchen" }
	local canReopen = state.phase == "offer" and state.chooser == user.id
	if canReopen then
		table.insert(choices, 1, "Show me the recipe again")
	end
	local choice = npc:askMenu("Keep cooking! The dish will not make itself.", choices)
	if canReopen and choice == 0 then
		local after = user.partyQuest
		if after ~= nil then
			after:signal("recipe")
		end
		return
	end
	askLeave("Leave the kitchen? You cannot come back into this run.")
	return
end

local owed = state.owed and state.owed[user.id]
if owed ~= nil then
	if not npc:askYesNo(`Thank you for your help! Here is your reward: #b{owed.certificates} #t{tangyoon.item.certificate}#(s)#k and EXP.`) then
		return
	end
	if not user:canHold(tangyoon.item.certificate, owed.certificates) then
		npc:sayOk("Make some room in your Etc inventory first, then talk to me again.")
		return
	end
	local after = user.partyQuest
	if after ~= nil then
		after:signal("claim")
	end
	npc:sayOk("Come back and cook with me again!")
	return
end

if state.claimed and state.claimed[user.id] == true then
	askLeave("Shall I show you back to the kitchen?")
	return
end
askLeave("You did not cook this dish with me, so there is nothing for you here. Shall I show you out?")
