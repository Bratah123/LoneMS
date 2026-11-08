--!strict
-- Honnou-ji (807050200-807050204) for one Kanna on Honnou-ji Infiltration 1-2 (57436, 57437): back to Momijigahara 2
local sengoku = require("lib/sengoku")

return {
	fields = {
		sengoku.field.honnoujiEasternWall,
		sengoku.field.honnoujiEasternWallExterior,
		sengoku.field.honnoujiTemple,
		sengoku.field.honnoujiEasternGrounds,
		sengoku.field.honnoujiEasternWallEscape,
	},
	returnField = sengoku.field.momijigahara2,
	returnPortal = sengoku.honnoujiReturnPortal,
}
