--!strict
-- Windflower Forest (100020200), portal east00: the Golem that took Camila (22557) waits in its own room
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.kidnappingOfCamila) and user:quest(story.quest.golemTemple).record ~= "2" then
	user:warp(story.field.golemTempleDoor, "out00")
end
user:warp(story.field.golemTempleEntrance, "west00")
