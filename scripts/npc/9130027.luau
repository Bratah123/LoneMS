--!strict
-- Honda Tadakatsu (9130027), Honnou-ji Eastern Wall (807050400): 57450 and 57451
local sengoku = require("lib/sengoku")
local hayatoStory = require("lib/hayato_story")
local kannaJob = require("lib/kanna_advancement")

if (sengoku.isHayato(user.job) and hayatoStory.npcTalk(npc, user)) or kannaJob.tadakatsu(npc, user) then
	return
end
npc:sayOk("I serve Lord Ieyasu. Whoever threatens him answers to my spear.")
