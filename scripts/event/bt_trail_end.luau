--!strict
-- 59142 End of the Line: a solo copy of the trail end 866402000 with Nonvon Leon
local victoria = require("lib/beast_tamer_victoria")

local rule = victoria.trailEndRule

return {
	fields = { victoria.field.trailEnd },
	returnField = victoria.field.elNath,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		victoria.trailEndEntered(instance, user, fieldId)
	end,
	onTimer = function(instance: Instance, name: string)
		victoria.trailEndTimer(instance, name)
	end,
}
