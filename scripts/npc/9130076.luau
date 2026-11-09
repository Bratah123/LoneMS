--!strict
-- Takeda Shingen (9130076), Honnou-ji Southern Gates (807050500): Sengoku Showdown (57453) and The Demon's Lair 1-3
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or kannaJob.takedaAtTheGates(npc, user) then
	return
end
npc:sayOk("Honnou-ji lies before us. Today we end Nobunaga's ambitions!")
