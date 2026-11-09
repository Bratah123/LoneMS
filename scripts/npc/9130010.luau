--!strict
-- Tsuchimikado Haruaki (9130010), Momijigaoka: the Kanna steps 57417-57439, the 2nd job, then the late story's
local kannaJob = require("lib/kanna_advancement")
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local story = require("lib/kanna_story")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or story.serve(npc, user) or story.offerSecondJob(npc, user) then
	return
end
if kannaJob.haruaki(npc, user) then
	return
end
npc:sayOk("Kanna! Have you been eating your vegetables? You can't defeat Nobunaga on an empty stomach.")
