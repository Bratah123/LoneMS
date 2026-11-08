--!strict
-- Heliseum Hideout (940000060), 25729: the walk in to node 0
local direction = require("lib/direction")
local pantheon = require("lib/kaiser_pantheon")

local race = pantheon.quest.competingForResources
local ready = user:itemCount(pantheon.item.laloongTail) >= pantheon.laloongTails
pantheon.enterStepField(user, field, race, ready)
if user:questState(race) ~= pantheon.kStarted then
	user:warp(pantheon.field.heliseumHideout)
end
direction.begin(user, { lock = false })
direction.walkTo(user, "right")
