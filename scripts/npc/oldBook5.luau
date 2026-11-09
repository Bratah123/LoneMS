--!strict
-- Spiruna (2032001), Old Man's House (200050001), Npc.wz script oldBook5: the Hayato quests 57132 and 57133
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("Go away, I'm trying to meditate.")
