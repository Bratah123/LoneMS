--!strict
-- Hidden Street: 2nd Job Advancement (931000100) for one Citizen class member: Schiller and the report
local resistance = require("lib/resistance")

return {
	fields = { resistance.field.secondJob },
	returnField = resistance.field.edelstein,
	timeLimit = resistance.secondJobSeconds,
}
