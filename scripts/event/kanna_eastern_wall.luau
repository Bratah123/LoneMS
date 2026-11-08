--!strict
-- Honnou-ji Eastern Wall (807050400) for one Kanna of The Fourth King of Heaven (57449) and Questionable Allegiance (57450)
local kannaJob = require("lib/kanna_advancement")

return {
	fields = { kannaJob.field.easternWall },
	-- Back to Momijigaoka, where Takeda and Haruaki send the user in again
	returnField = kannaJob.field.momijigaoka,
	timeLimit = 30 * 60,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if instance:mobCount(fieldId, kannaJob.mob.odaPursuer) > 0 then
			return
		end
		kannaJob.spawnPursuers(user, function(x: number, y: number)
			instance:spawnMobs(fieldId, kannaJob.mob.odaPursuer, x, y)
		end)
	end,
}
