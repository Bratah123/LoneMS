--!strict
-- Giant Tree (101030000), portal in00: Jeppi's Hideout, private while the Dark Disciples of 2631 are there
local dualBlade = require("lib/dual_blade")

local jeppi = user:questState(dualBlade.quest.jeppi)
if jeppi == dualBlade.kStarted then
	user:createInstance("dual_blade_jeppi")
end
if jeppi == dualBlade.kCompleted then
	user:warp(dualBlade.field.jeppisHideout, "out00")
end
