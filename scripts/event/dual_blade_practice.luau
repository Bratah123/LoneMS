--!strict
-- Ryden's Practice Places 1 and 3 for one Dual Blade recruit (Spy Training 2606 and 2608)
local dualBlade = require("lib/dual_blade")

return {
	fields = { dualBlade.field.practicePlace1, dualBlade.field.practicePlace3 },
	returnField = dualBlade.field.practicePlaceEntrance,
	-- Ten minutes for the boxes or Mano, then back to the entrance
	timeLimit = 10 * 60,
}
