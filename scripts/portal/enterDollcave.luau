--!strict
-- Where the Forest Ends (101030500), portal in00: the Abandoned Cave of the Doll Left Behind, 22549 to 22566
local story = require("lib/evan_story")

local culprit = user:questState(story.quest.culpritInTheCave)
if culprit ~= story.kNotStarted and not story.isCompleted(user, story.quest.permissionToJoin) then
	user:warp(story.field.dollCave, "out00")
end
user:message("A mysterious force prevents you from entering.")
