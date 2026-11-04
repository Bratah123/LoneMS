--!strict
-- Jeppi's Hideout (910100200), The Kerning City Book Store Owner 2 (2631): 10 Dark Disciples of the user's own
local dualBlade = require("lib/dual_blade")

-- Two Dark Disciples at each x around Jeppi
local discipleXs = { -200, -100, 0, 100, 200 }
local disciplesPerX = 2
local spawnY = 100

if not dualBlade.isStarted(user, dualBlade.quest.jeppi) then
	return
end
dualBlade.enterSolo(user, field.id, "dual_blade_jeppi")
if field:mobCount(dualBlade.mob.darkDisciple) > 0 then
	return
end
for _, x in discipleXs do
	field:spawnMobs(dualBlade.mob.darkDisciple, x, spawnY, disciplesPerX)
end
