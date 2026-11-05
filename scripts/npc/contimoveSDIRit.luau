--!strict
-- Olaf (1002101), Lith Harbor (104000000): sails to Slumbering Dragon Island after Shipshape (22579) or for 22300
local story = require("lib/evan_story")

if not story.isCompleted(user, story.quest.shipshape) and not story.isStarted(user, story.quest.herosSuccession) then
	npc:sayOk("Ahoy! My ship's not seaworthy yet. One day I'll sail out to that island I saw in my youth...")
	return
end
if not npc:askYesNo("The ship is ready! Shall we set sail for #bSlumbering Dragon Island#k?") then
	npc:sayOk("Let me know when you're ready to sail.")
	return
end
user:warp(story.field.shipToIsland)
