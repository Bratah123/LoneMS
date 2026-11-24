--!strict
-- Near the Ice Ravine Graves (921120400), portal out00: return revived member to the active stage
local shammos = require("lib/shammos")

local run = user.partyQuest
if run ~= nil then
	local target = shammos.stageField[run.stage]
	if target ~= nil then
		user:warp(target)
		return
	end
end

user:warp(shammos.field.result)
