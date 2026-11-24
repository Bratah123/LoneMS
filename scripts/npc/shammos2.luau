--!strict
-- Message from Shammos (2022006), Ancient Ice Cave (921120300): hidden NPC fallback
local partyQuest = require("lib/party_quest")
local shammos = require("lib/shammos")

local run = user.partyQuest
if run == nil or run.state.rexDown == true then
	if npc:askYesNo("Rex is defeated! Would you like to return to Spiegelmann's Guest House?") then
		user:warp(shammos.field.guestHouse)
	end
	return
end

partyQuest.sayWithQuit(npc, user, "Heh... Rex will crush you all!")
