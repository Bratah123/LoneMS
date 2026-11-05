--!strict
-- Cave of Silence (914100020), portals scr00-scr09: the wall turns the user back, and 22580 records it
local story = require("lib/evan_story")

local island = user:quest(story.quest.dragonIsland)
if story.isStarted(user, story.quest.slumberingDragonIsland) and island.record == "1" then
	island:setRecord("2")
end
user:warp(story.field.islandForest, "in00")
