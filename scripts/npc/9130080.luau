--!strict
-- Sanada Yukimura (9130080), Honnou-ji Eastern Wall: the Hayato quests 57140 and 57141
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("I shall remain here to protect the escape route.")
