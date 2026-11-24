--!strict
-- Ancient Ice Cave (921120300), portal out00: leave to Guest House after Rex dies, or quit confirmation early
local partyQuest = require("lib/party_quest")
local shammos = require("lib/shammos")

local run = user.partyQuest
if run == nil or run.state.rexDown == true then
	user:warp(shammos.field.guestHouse)
	return
end

partyQuest.askQuit(
	user:speaker(shammos.npc.lobby),
	user,
	"Rex has not been defeated yet! Do you want to quit the party quest? Everyone in your party will be warped out."
)
