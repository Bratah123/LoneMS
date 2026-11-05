--!strict
-- Shipwreck Treasure Chest (2302006), Ocean I.C. to Turban Shell Hill: Captain Alpha's Buckle for Making a Bigger Saddle (22407)
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.makingABiggerSaddle) and not user:hasItem(story.item.captainAlphasBuckle, story.buckleCount) then
	reactor:dropItem(story.item.captainAlphasBuckle)
end
