--!strict
-- Mouri Motonari (9130008), Momijigaoka: the Kanna steps 57403-57417
local kannaJob = require("lib/kanna_advancement")
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local story = require("lib/kanna_story")

if
	(sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user))
	or story.serve(npc, user)
	or kannaJob.mouri(npc, user)
then
	return
end
npc:sayOk("Momijigaoka is a sacred place, a slice of Japan. Treat it with respect.")
