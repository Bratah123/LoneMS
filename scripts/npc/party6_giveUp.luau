--!strict
-- Ellin Forest Milepost (2133002) in the maze: quit the party quest for the whole party
local partyQuest = require("lib/party_quest")
local poisonHaze = require("lib/poison_haze")

if user.partyQuest ~= nil then
	partyQuest.askQuit(
		npc,
		user,
		"Do you want to leave the forest? Everyone in your party will be warped out and PQ items will be taken."
	)
	return
end
if npc:askYesNo("Do you want to leave the forest?") then
	user:warp(poisonHaze.field.guestHouse)
end
