--!strict
-- Uesugi Kenshin (9130009), Momijigaoka: the start of 57412
local sengoku = require("lib/sengoku")
local story = require("lib/kanna_story")

if (sengoku.isHayato(user.job) and sengoku.hayato.npcTalk(npc, user)) or story.serve(npc, user) then
	return
end
npc:sayOk("A warrior's blade must never rest for long.")
