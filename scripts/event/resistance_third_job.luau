--!strict
-- Hidden Street: 3rd Job Advancement (931000200) for one Citizen class member: the Map.wz Energy Conducting Device
local resistance = require("lib/resistance")

return {
	fields = { resistance.field.thirdJob },
	returnField = resistance.field.powerPlantSecurity,
	timeLimit = resistance.thirdJobSeconds,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		user:message("Destroy the Energy Conducting Device!")
	end,
}
