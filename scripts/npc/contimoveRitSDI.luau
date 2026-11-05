--!strict
-- Olaf (1013207), on his ship and the shore of Slumbering Dragon Island: the voyage between the island and Lith Harbor
local story = require("lib/evan_story")

if user.fieldId == story.field.shipToIsland then
	if npc:askYesNo("We're almost there. Shall we go ashore on #bSlumbering Dragon Island#k?") then
		user:warp(story.field.islandShore)
	end
	return
end
if user.fieldId == story.field.shipToLith then
	if npc:askYesNo("We're almost back. Shall we go ashore at #m104000000#?") then
		user:warp(story.field.lithHarbor)
	end
	return
end
if not npc:askYesNo(`Shall we sail back to #m{story.field.lithHarbor}#?`) then
	npc:sayOk("I'll be waiting here. Take your time.")
	return
end
user:warp(story.field.shipToLith)
