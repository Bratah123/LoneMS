--!strict
-- Dimensional World (910540000), portal in000. Each explorer branch fights
-- its instructor's clone in its own field, inside the user's instance
local advancement = require("lib/job_advancement")

local target = advancement.dimensionField(user.job)
if target == nil or not advancement.hasThirdJobQuest(user) then
	return
end
user:warp(target, 0)
