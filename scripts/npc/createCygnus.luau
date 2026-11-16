--!strict
-- Shinsoo (1101001 and its copies, Npc.wz script createCygnus): the start of the Kaiser's Just Like Magnus (25780)
local maple = require("lib/kaiser_maple")

if require("lib/mihile_npc").talk(npc, user) then
	return
end
if maple.shinsoo(npc, user) then
	return
end
npc:sayOk("I am #p1101001#, the guardian of the Empress. Do you need anything else?")
