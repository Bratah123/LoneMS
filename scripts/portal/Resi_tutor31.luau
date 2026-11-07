--!strict
-- Suspicious Laboratory (931000010), portal tutor00: Vita calls out from her vat once
local resistance = require("lib/resistance")

if resistance.tutorialKey(user, resistance.vitaKey) == "" then
	resistance.vitaCallsOut(user:speaker(resistance.npc.vita), user)
end
