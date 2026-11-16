--!strict
-- The Mihile Temple of Time copy: the Corridor, the Schism and Paths, the Foyer, the Altar and its prison
local temple = require("lib/mihile_temple")

return {
	fields = {
		temple.field.corridor,
		temple.field.dimensionalSchism,
		temple.field.pathOfDarkness1,
		temple.field.pathOfDarkness2,
		temple.field.foyer,
		temple.field.altar,
		temple.field.prison,
	},
	returnField = temple.field.threeDoors,
}
