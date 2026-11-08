--!strict
-- Ilji (1061019) in Sleepywood: the Kaiser's 25768 / 25769 and the Drake Attack line 2581-2585
local maple = require("lib/kaiser_maple")

if maple.ilji(npc, user) then
	return
end
npc:sayOk("Hm? I'm training right now.")
