--!strict
-- Practice Place 1 (103050510), Spy Training 1 (2606): the boxes in a copy of the user's own
local dualBlade = require("lib/dual_blade")

-- x of each box on the floor at y 152, the odd one (9300521) in the middle
local boxes = { -500, -300, -100, 100, 300 }
local oddBox = 3
local spawnY = 140

if not dualBlade.isStarted(user, dualBlade.quest.spyTraining1) then
	return
end
dualBlade.enterSolo(user, field.id, "dual_blade_practice")
if field:mobCount() > 0 then
	return
end
for index, x in boxes do
	local box = if index == oddBox then dualBlade.mob.oddPlayHouse else dualBlade.mob.playHouse
	field:spawnMobs(box, x, spawnY)
end
