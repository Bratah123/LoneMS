--!strict
-- Cygnus (1101000), Ereve: the end of 57427, the Cygnus Knights' 20892-20894 and titles
local cygnus = require("lib/cygnus_advancement")
local story = require("lib/kanna_story")

if require("lib/mihile_npc").talk(npc, user) then
	return
end
if require("lib/mercedes_story").npcTalk(npc, user) then
	return
end
if require("lib/shade_advancement").npcTalk(npc, user) then
	return
end

if story.serve(npc, user) then
	return
end
if cygnus.empress(npc, user) then
	return
end
npc:sayOk("Welcome to Ereve. May the light of the Cygnus Knights guide you.")
