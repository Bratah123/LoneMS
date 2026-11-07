--!strict
-- Defeat the Guards! (23205), end script, Arkarium (2159309): the five battle skills go, then the duel
local story = require("lib/demon_story")

if not quest:canComplete(npc.id) then
	npc:sayOk("Hmph. My guards are still standing.")
	return
end
story.finishGuards(user)
