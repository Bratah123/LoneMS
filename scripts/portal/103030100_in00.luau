--!strict
-- Wild Crocodile Swamp (103030100) and its copy 910350211, portal in00: the Hut in the Swamp, or its copy during 2620
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.hutInTheSwamp) then
	user:warp(dualBlade.field.hutCopy, "out00")
end
user:warp(dualBlade.field.swampHut, "out00")
