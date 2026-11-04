--!strict
-- Hideout copy (910350240), portal sec00: the Dark Lord's Clone of A Difficult Decision (2643)
local dualBlade = require("lib/dual_blade")

-- In front of the Dark Lord, who stands at x -1082
local cloneX = -900
local cloneY = 40

if not dualBlade.isStarted(user, dualBlade.quest.difficultDecision) then
	return
end
if user.instanceId == dualBlade.kSharedInstance then
	user:createInstance("dual_blade_clone")
end
if user.field:mobCount(dualBlade.mob.darkLordsClone) == 0 then
	user.field:spawnMobs(dualBlade.mob.darkLordsClone, cloneX, cloneY)
end
