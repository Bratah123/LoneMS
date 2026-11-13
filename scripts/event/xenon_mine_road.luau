--!strict
-- Road to the Mine 1 (310040000) for one Xenon on Only the Brave (23612): the copy where that client sees Stephan (2159421)
local xenon = require("lib/xenon")

-- Time for the hat deal, then back to the shared road
local roadSeconds = 30 * 60

return {
	fields = { xenon.field.roadToTheMine },
	returnField = xenon.field.roadToTheMine,
	timeLimit = roadSeconds,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if fieldId == xenon.field.roadToTheMine and user.fieldId == fieldId then
			user:showNpc(xenon.npc.stephan, true)
		end
	end,
}
