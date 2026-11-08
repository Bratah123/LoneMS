--!strict
-- A Training Dojo (807030000-807030200) for one Kanna on Adaptation 1-3 (57404-57406): Map.wz places its mobs
local sengoku = require("lib/sengoku")

return {
	fields = { sengoku.field.trainingDojo1, sengoku.field.trainingDojo2, sengoku.field.trainingDojo3 },
	returnField = sengoku.field.momijigaoka,
	returnPortal = sengoku.dojoReturnPortal,
}
