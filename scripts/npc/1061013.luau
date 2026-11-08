--!strict
-- Gwin (1061013) at the Cursed Temple: the end of the Kaiser's The Dark Source (25770)
local maple = require("lib/kaiser_maple")

if maple.gwin(npc, user) then
	return
end
npc:sayOk("Urghhhh... The evil monsters of the Cursed Temple... Argh...")
