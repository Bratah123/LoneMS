--!strict
-- Shammos (2022009), Ice Ravine 1 (921120005): Stage 1 progress check and advance to Stage 2
local partyQuest = require("lib/party_quest")
local shammos = require("lib/shammos")

local run = user.partyQuest
if run == nil then
	if npc:askYesNo("Do you want to leave Ice Ravine 1?") then
		user:warp(shammos.field.result)
	end
	return
end

if run.state.stage1Cleared ~= true then
	local left = user.field:mobCount()
	partyQuest.sayWithQuit(
		npc,
		user,
		`There are still #b{left}#k monsters left in Ice Ravine 1. Defeat all of them before we move on!`
	)
	return
end

if not run.isLeader then
	partyQuest.sayWithQuit(
		npc,
		user,
		"All the monsters are gone! Have your party leader talk to me so we can move into Ice Ravine 2."
	)
	return
end

local choice = partyQuest.askMenuWithQuit(
	npc,
	user,
	"You defeated every Hoblin in Ice Ravine 1! Shall we head into Ice Ravine 2?",
	{ "Move to Ice Ravine 2" }
)
if choice == 0 then
	run:signal("advanceStage1")
end
