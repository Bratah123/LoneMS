--!strict
-- Kerning City (103000000), portal in02: the Pharmacy, or its copy of the user's own during 2614
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.nella) then
	user:createInstance("dual_blade_pharmacy")
end
user:warp(dualBlade.field.pharmacy, "out00")
