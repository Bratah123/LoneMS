--!strict
-- Tae Soo (2091003), Peach Farm 1: the Kanna quests 57441-57443
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or kannaJob.taeSoo(npc, user) then
	return
end
npc:sayOk("These are the finest peach trees in all of Maple World. Don't let the monkeys near them.")
