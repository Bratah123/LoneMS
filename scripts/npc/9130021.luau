--!strict
-- Princess Sakuno (9130021), Momijigaoka: the Kanna steps from Internal Affairs (57439) on
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local story = require("lib/kanna_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or story.serve(npc, user) or kannaJob.sakuno(npc, user) then
	return
end
npc:sayOk("Welcome to Momijigaoka. Please, make yourself at home.")
