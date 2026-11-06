--!strict
-- The Black Road (914000000-914000500) for one new Legend, with the burning forests' forced stats
local aran = require("lib/aran")

return {
	fields = aran.tutorialFields,
	returnField = aran.field.woundedSoldiersCamp,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if aran.isBurningForest(fieldId) and user.fieldId == fieldId then
			user:setForcedStat(aran.burningForestStats)
		end
	end,
}
