--!strict
-- Eurek the Alchemist (2040050), Leafre: Tracking Down the Sender (53251) for a Jett
local jett = require("lib/jett")

if jett.returnToBarrier(npc, user) then
	return
end
npc:sayOk("Alchemy is a science of patience. Come back when you have something worth transmuting.")
