--!strict
-- West Sanctum (940000100), 25743: the walk in to node 0
local direction = require("lib/direction")
local pantheon = require("lib/kaiser_pantheon")

local westSanctum = pantheon.quest.westSanctum
pantheon.enterStepField(user, field, westSanctum)
if user:questState(westSanctum) ~= pantheon.kStarted then
	user:warp(pantheon.field.westSanctumRansacked)
end
direction.begin(user, { lock = false })
direction.walkTo(user, "left")
