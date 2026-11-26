--!strict
-- The Ice Knight's Curse revive room (932000400), portal out00: return a revived member to the active stage
local iceKnightPq = require("lib/ice_knight_pq")

local run = user.partyQuest
if run ~= nil and run.name == iceKnightPq.event then
	local target = iceKnightPq.stageField[run.stage]
	if target ~= nil then
		user:warp(target)
		return
	end
end

user:warp(iceKnightPq.field.exitRoom)
