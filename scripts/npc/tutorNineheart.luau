--!strict
-- Neinheart (1101002 and its copies, Npc.wz script tutorNineheart): the Kaiser's 25779, 25781 and 25785
local maple = require("lib/kaiser_maple")

if maple.neinheart(npc, user) then
	return
end
npc:sayOk("I am #p1101002#, the strategist of the Cygnus Knights. Ereve welcomes you.")
