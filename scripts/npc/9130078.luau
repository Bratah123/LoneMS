--!strict
-- Takigawa Kazumasu (9130078), spawned in the temple's aftermath (807050505): the end of The Demon's Lair 3 (57456)
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) then
	return
end
kannaJob.finishDemonsLair3(npc, user, user:quest(kannaJob.quest.demonsLair3))
