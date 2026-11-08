--!strict
-- Do Gong (2091001), Mu Lung Temple: the Kanna quests 57443-57445
local sengoku = require("lib/sengoku")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and sengoku.hayato.npcTalk(npc, user)) or kannaJob.doGong(npc, user) then
	return
end
npc:sayOk("The energy of Mu Lung flows through all things. Train your body and your mind will follow.")
