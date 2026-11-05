--!strict
-- Path Behind the Mine (310040210), portal in00: Gelimer's Laboratory while 22613 wants Black Wing Emblems
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.sameEnemy) then
	user:warp(story.field.insideTheLab, "out00")
end
user:message("The door to the laboratory is locked.")
