--!strict
-- Practice Place 3 (103050530), Spy Training 3 (2608): Training Mano in a copy of the user's own
local dualBlade = require("lib/dual_blade")

local manoX = -209
local manoY = 140

if not dualBlade.isStarted(user, dualBlade.quest.spyTraining3) then
	return
end
dualBlade.enterSolo(user, field.id, "dual_blade_practice")
if field:mobCount(dualBlade.mob.trainingMano) == 0 then
	field:spawnMobs(dualBlade.mob.trainingMano, manoX, manoY)
end
