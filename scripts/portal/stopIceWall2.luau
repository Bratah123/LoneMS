--!strict
-- Cave of Silence (914100022), portals scr00-scr09: the Ice Wall turns the user back until the altar took the bone
local story = require("lib/evan_story")

if user:quest(story.quest.boneOffered).record == "1" then
	return
end
user:warp(story.field.altarCave, "out00")
