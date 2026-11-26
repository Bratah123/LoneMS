--!strict
-- Crimson Sky revive rooms (240080040 / 240080050), portal out00: back to the run's current stage
local dragonRider = require("lib/dragon_rider")

local run = user.partyQuest
if run ~= nil then
	local target = dragonRider.stageField[run.stage]
	if target ~= nil then
		user:warp(target)
		return
	end
end
dragonRider.leave(user)
