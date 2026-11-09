--!strict
-- Yamanaka Yukimori (9130031), Unfamiliar Hillside: the Hayato quests 57102-57104
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("Momijigaoka is at the top of that hill. The others are waiting there.")
