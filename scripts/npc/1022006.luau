--!strict
-- Winston (1022006), Perion and 690000056: the Mercedes story and the Mihile story
if require("lib/mihile_npc").talk(npc, user) then
	return
end
if require("lib/mercedes_story").npcTalk(npc, user) then
	return
end
npc:sayOk("Hm? Do you need something from me?")
