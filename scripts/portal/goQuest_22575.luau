--!strict
-- Chief's Residence (211000001), portal out01: the Forest of the Dead of 22575 and 22577
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.secondMission) or story.isStarted(user, story.quest.lostBlackKey) then
	user:warp(story.field.forestOfTheDead)
end
user:message("The door is locked.")
