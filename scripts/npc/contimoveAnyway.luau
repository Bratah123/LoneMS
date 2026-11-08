--!strict
-- Renault (1400003), Lumiere's captain in the Pilothouse (150010100)
local phantom = require("lib/phantom")

if not phantom.isPhantom(user) then
	npc:sayOk("Welcome aboard Lumiere. Mind you don't touch anything on the bridge.")
	return
end
npc:sayNext("Captain Renault, at your service, Master. Lumiere flies wherever you please.")
phantom.departure(npc, user)
