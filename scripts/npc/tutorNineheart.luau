--!strict
-- Neinheart (1101002 and its copies, Npc.wz script tutorNineheart): the Kaiser's 25779, 25781 and 25785, the Kanna's 57421-57428
local maple = require("lib/kaiser_maple")
local kannaStory = require("lib/kanna_story")

if maple.neinheart(npc, user) then
	return
end
if kannaStory.serve(npc, user) then
	return
end
npc:sayOk("I am #p1101002#, the strategist of the Cygnus Knights. Ereve welcomes you.")
