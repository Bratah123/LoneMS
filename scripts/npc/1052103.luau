--!strict
-- Nella (1052103), Kerning City (103000000)
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.nella) then
	npc:sayOk("You still haven't gone to the #bPharmacy#k? I'm telling you the place is infested with monsters. MONSTERS!")
	return
end
npc:sayOk("I got so many requests from the townspeople today! I need help here...")
