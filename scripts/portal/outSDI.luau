--!strict
-- Cave of Silence (914100022), portal out00: leaving after the offering starts Mir's premonition (22589)
local story = require("lib/evan_story")

local left = user:quest(story.quest.leftTheCave)
if user:quest(story.quest.boneOffered).record == "1" and left.record == "" then
	left:setRecord("1")
end
user:warp(story.field.islandForest, "in00")
