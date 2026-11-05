--!strict
-- Altar 1409000, Cave of Silence (914100022): the Gruesome Bone dropped on it breaks the Ice Wall for 22588
local story = require("lib/evan_story")

local offered = user:quest(story.quest.boneOffered)
if story.isStarted(user, story.quest.fifthMission) and offered.record ~= "1" then
	offered:setRecord("1")
	return
end
log(`{user.name} dropped the bone on altar {reactor.id} without 22588 in progress`)
