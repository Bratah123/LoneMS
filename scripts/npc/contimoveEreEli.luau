--!strict
-- Kiriru (1100003) at the Sky Ferry (130000210): the boat to Victoria Island, and Neinheart's boat to Perion for Mihile's 20779
local story = require("lib/mihile_story")

if story.kiriru(npc, user) then
	return
end
if not npc:askYesNo("Would you like to go to Victoria Island?") then
	npc:sayOk("Let me know whenever you are heading toward Victoria Island.")
	return
end
user:warp(story.field.victoriaBound)
