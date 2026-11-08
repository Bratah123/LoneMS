--!strict
-- East Pantheon Border (940000180), 25761: Tear follows to node 0
local direction = require("lib/direction")
local kaiser = require("lib/kaiser")
local pantheon = require("lib/kaiser_pantheon")

-- Behind the arrival point (x 914) on the floor at y 29
local tearX, tearY = 820, 29

local shortGoodbye = pantheon.quest.shortGoodbye
pantheon.enterStepField(user, field, shortGoodbye)
if user:questState(shortGoodbye) ~= pantheon.kStarted then
	user:warp(pantheon.field.pantheon)
end
pantheon.sceneNpc(field, kaiser.npc.tear2, tearX, tearY)
direction.begin(user, { lock = false })
direction.walkTo(user, "right")
