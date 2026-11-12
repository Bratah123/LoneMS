--!strict
-- Captain Hwang (2092001), Herb Town: the way back to the 22587 hideout
local story = require("lib/evan_story")

local map = user:quest(story.quest.mapOfTurtleIsland)
-- Only the q22587s warp reaches 925110001, the one field with its mobs
if map.state == story.kStarted and not map:canComplete() then
	if npc:askYesNo("Those Red-Nose Pirates are still out there. Shall I send you back to their hideout?") then
		user:warp(story.field.pirateHideout)
	end
	npc:sayOk("Come back when you're ready. The map is yours once those pirates are dealt with.")
	return
end
npc:sayOk("Lord Pirate may be powerful, and so are its disciples, but I will do whatever it takes to protect this beautiful town!")
