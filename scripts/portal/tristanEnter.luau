--!strict
-- Bottom of the Temple (105100100), portal in00: Tristan's Tomb while his spirit calls (2634)
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.tristansSpirit) then
	user:warp(dualBlade.field.tristansTomb, "in00")
end
