--!strict
-- Frog House (922030000), portal tel00: Hiver's way to Turtle Island, from the Fifth Mission (22588) to 22590
local story = require("lib/evan_story")

local onTheIsland = { story.quest.fifthMission, story.quest.dangerousPremonition, story.quest.voiceOfTheSleepingDragon }

for _, questId in onTheIsland do
	if story.isStarted(user, questId) then
		user:warp(story.field.islandForest, "west00")
	end
end
user:message("You can't go to Turtle Island right now.")
