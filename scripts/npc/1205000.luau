--!strict
-- Afrien (1205000), Cave of Silence (914100021): the sleeping Onyx Dragon of Mir's story and Hero's Succession
local story = require("lib/evan_story")

if story.isStarted(user, story.quest.thePast) and user:quest(story.quest.afriensMemory).record ~= "1" then
	if npc:askYesNo("Have you not seen the past yet? Shall I show you my memories again?") then
		user:warp(story.field.afriensMemory)
	end
	return
end
npc:sayOk("Master of my child... May the blessings of heaven be with you.")
