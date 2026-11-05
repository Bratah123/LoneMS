--!strict
-- Mine Entrance (310040200), portal east00: Hiver's trap while Into the Mine (22611) is open
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.intoTheMine) and user:quest(story.quest.mineTrap).record ~= "1" then
	user:createInstance(story.event.mineTrap, story.field.mineTrap)
end
user:warp(310050000, "west00")
