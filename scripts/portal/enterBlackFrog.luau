--!strict
-- Ludibrium Village (220000300), portal scr00: the Frog House of the Black Wings from 22581, Hiver during Rage (22596)
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.rage) then
	user:warp(story.field.hiversRoom, "out00")
end
local invited = user:questState(story.quest.beforeThirdMission)
if invited ~= story.kNotStarted and not story.isCompleted(user, story.quest.rage) then
	user:warp(story.field.blackWingHideout, "out00")
end
user:message("The door is locked.")
