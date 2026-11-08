--!strict
-- Tae Sang (2091002), Tae Sang's House: the Kanna quests 57440 and 57441
local sengoku = require("lib/sengoku")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and sengoku.hayato.npcTalk(npc, user)) or kannaJob.taeSang(npc, user) then
	return
end
npc:sayOk("Welcome to Mu Lung. Have you seen the peach blossoms this year?")
