--!strict
-- Hashiba Hideyoshi (9130025), Honnou-ji Eastern Wall (807050400): 57449 and 57450
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or kannaJob.hideyoshi(npc, user) then
	return
end
npc:sayOk("Nobunaga has eyes everywhere. Speak quietly.")
