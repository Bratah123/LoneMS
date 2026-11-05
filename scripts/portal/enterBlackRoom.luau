--!strict
-- Orbis Tower <16th Floor> (200080600), portal in00: the Secret Room of the Hidden Brick, 22566 until 22567 ends
local story = require("lib/evan_story")

local joined = user:questState(story.quest.permissionToJoin)
if joined ~= story.kNotStarted and not story.isCompleted(user, story.quest.firstMission) then
	user:warp(story.field.hiddenBrickRoom, "out00")
end
user:message("The entrance was destroyed. It will be difficult to get in.")
