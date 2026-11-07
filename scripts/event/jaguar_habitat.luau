--!strict
-- Jaguar Habitat (931000500) for one Wild Hunter: the Map.wz Tamable Jaguars 9304000-9304004 to Capture
local resistance = require("lib/resistance")
local wildHunter = require("lib/wild_hunter")

return {
	fields = { resistance.field.jaguarHabitat },
	returnField = resistance.field.secretPlaza,
	timeLimit = wildHunter.habitatSeconds,
}
