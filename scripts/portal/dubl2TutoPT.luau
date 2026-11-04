--!strict
-- Starting Place (103050900), portal in00: Shiba's training ground once Ryden sent the user
local dualBlade = require("lib/dual_blade")

if user:questState(dualBlade.quest.embarking) ~= dualBlade.kNotStarted then
	user:warp(dualBlade.field.trainingGroundEntrance, 0)
end
user:openNpc(dualBlade.npc.ryden)
