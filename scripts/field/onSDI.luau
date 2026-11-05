--!strict
-- Snowy Forest (914100010), every entry: arriving after Shipshape (22579) opens 22580
local story = require("lib/evan_story")

local island = user:quest(story.quest.dragonIsland)
if story.isCompleted(user, story.quest.shipshape) and island.record == "" then
	island:setRecord("1")
end
