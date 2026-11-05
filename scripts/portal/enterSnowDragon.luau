--!strict
-- Snowy Forest (914100010), portal in00: the cave of the user's step in the story
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.fifthMission) then
	user:warp(story.field.altarCave, "out00")
end
if story.isStarted(user, story.quest.dangerousPremonition) then
	user:warp(story.field.ambushCave, "out00")
end
if user:questState(story.quest.voiceOfTheSleepingDragon) ~= story.kNotStarted or story.isStarted(user, story.quest.herosSuccession) then
	user:warp(story.field.peacefulCave, "out00")
end
user:warp(story.field.iceWall, "out00")
