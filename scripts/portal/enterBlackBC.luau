--!strict
-- Frog House (922030000), portal tel01: the Sky Terrace (22583) or the safe (22584)
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.freeSpirits) then
	user:warp(story.field.skyTerrace, "out00")
end
if story.isStarted(user, story.quest.doorBlocks) then
	user:warp(story.field.safe, "out00")
end
user:message("The way is blocked.")
