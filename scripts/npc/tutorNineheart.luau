--!strict
-- Neinheart (1101002 and its copies, Npc.wz script tutorNineheart): the Kaiser's 25779, 25781 and 25785, the Kanna's 57421-57428, Kritias 32490-32524, the Cygnus Knights' 20860-20892
local cygnus = require("lib/cygnus_advancement")
local maple = require("lib/kaiser_maple")
local kannaStory = require("lib/kanna_story")
local kritias = require("lib/kritias")

if require("lib/mihile_npc").talk(npc, user) then
	return
end
if require("lib/mercedes_story").npcTalk(npc, user) then
	return
end

if maple.neinheart(npc, user) then
	return
end
if kannaStory.serve(npc, user) then
	return
end
if kritias.neinheart(npc, user) then
	return
end
if cygnus.neinheart(npc, user) then
	return
end
if kritias.neinheartOffer(npc, user) then
	return
end
npc:sayOk("I am #p1101002#, the strategist of the Cygnus Knights. Ereve welcomes you.")
