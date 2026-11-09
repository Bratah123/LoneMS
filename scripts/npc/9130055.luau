--!strict
-- Takeda Shingen (9130055), Maple Hill Road 2: the Hayato quests 57112 and 57113
local story = require("lib/hayato_story")

if story.npcTalk(npc, user) then
	return
end
npc:sayOk("These Oda dogs never stop coming. Good thing my hair never stops being glorious.")
