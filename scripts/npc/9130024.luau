--!strict
-- Yamanaka Yukimori (9130024), Momijigaoka Entrance: the end of The New Base (57104)
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("Momijigaoka is just ahead. I wish you well.")
