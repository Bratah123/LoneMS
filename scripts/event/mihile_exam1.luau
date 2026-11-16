--!strict
-- Entry Testing Grounds (913070800) for one Mihile on Knighthood Examination 1 (20807): its Map.wz Tae Roon
local advancement = require("lib/mihile_advancement")
local mihile = require("lib/mihile")

return {
	fields = { advancement.field.entryTestingGrounds },
	returnField = mihile.field.kerning,
	timeLimit = mihile.examSeconds,
	showClock = true,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		user:message(`Defeat Exam Instructor Tae Roon within {mihile.examSeconds // 60} minutes.`)
	end,
}
