--!strict
-- Kerning City (103000000), portal in03: the Thieves' Hideout, or the copy a Dual Blade story quest uses
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.difficultDecision) then
	user:createInstance("dual_blade_clone")
end
if dualBlade.isStarted(user, dualBlade.quest.truthCannotBeHidden) then
	user:warp(dualBlade.field.confrontationHideout, "out00")
end
if dualBlade.isStarted(user, dualBlade.quest.jazzBar) then
	user:warp(dualBlade.field.hideoutCopy, "out00")
end
user:warp(dualBlade.field.hideout, "out00")
