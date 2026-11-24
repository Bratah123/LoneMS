--!strict
-- Ice Ravine 2 & 3 (921120100/921120200), portal out00: fallback outside an active PQ run
local shammos = require("lib/shammos")

if user.partyQuest == nil then
	user:warp(shammos.field.result)
	return
end

user:message("The exit is not open yet. Escort Shammos to the end of the ravine first.")
