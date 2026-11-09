--!strict
-- Tokugawa Ieyasu (9130087), Dead Mine III (211041700), Npc.wz script Ranmaru_check_eNum: Kanna's 57477 and 57478
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or kannaJob.tokugawa(npc, user) then
	return
end
npc:sayOk("Mori Ranmaru is hiding somewhere in these mines. I will find his altar.")
