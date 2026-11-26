--!strict
-- Tokugawa Ieyasu (9130087), Dead Mine III (211041700), Npc.wz script Ranmaru_check_eNum: the Mori Ranmaru story talks and the way to his altar
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")
local ranmaru = require("lib/ranmaru")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or kannaJob.tokugawa(npc, user) then
	return
end
ranmaru.talkTokugawa(npc, user)
