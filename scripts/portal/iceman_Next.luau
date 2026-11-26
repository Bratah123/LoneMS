--!strict
-- Dangerous Forest Alley and Dangerous Forest (932000100/932000200), portal out00: fallback outside an active PQ run
local iceKnightPq = require("lib/ice_knight_pq")

if user.partyQuest == nil then
	user:warp(iceKnightPq.field.exitRoom)
	return
end

user:message("The exit is not open yet. Escort the Iceman to the end of the forest first.")
