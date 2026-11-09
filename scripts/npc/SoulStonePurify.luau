--!strict
-- Takeda Shingen (9130000), Momijigaoka, Npc.wz script SoulStonePurify: the Kanna steps from An Eye on Honnou-ji (57435) on
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local story = require("lib/kanna_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or story.serve(npc, user) or kannaJob.takeda(npc, user) then
	return
end
if kannaJob.isKanna(user) then
	npc:sayOk("Kanna! Your spirit burns as bright as my hair. Keep training, the alliance needs you.")
	return
end
npc:sayOk("I am Takeda Shingen, the Tiger of Kai. My hair and I welcome you to Momijigaoka.")
