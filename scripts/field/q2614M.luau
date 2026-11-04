--!strict
-- Pharmacy copy (910350200), Helping Nella with Her Problem (2614): 15 Annoying Stirges of the user's own
local dualBlade = require("lib/dual_blade")

-- Three Stirges at each x, dropped onto the basement floor
local stirgeXs = { -200, -120, -40, 40, 120 }
local stirgesPerX = 3
local spawnY = 100

if not dualBlade.isStarted(user, dualBlade.quest.nella) then
	return
end
dualBlade.enterSolo(user, field.id, "dual_blade_pharmacy")
if field:mobCount(dualBlade.mob.annoyingStirge) > 0 then
	return
end
for _, x in stirgeXs do
	field:spawnMobs(dualBlade.mob.annoyingStirge, x, spawnY, stirgesPerX)
end
