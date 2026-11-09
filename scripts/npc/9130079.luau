--!strict
-- Yamanaka Yukimori (9130079), Orbis: the Hayato quests 57131, 57132 and 57137
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("The clouds here make me dizzy. I miss solid ground.")
