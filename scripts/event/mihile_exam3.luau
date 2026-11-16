--!strict
-- Neinheart's Testing Grounds (913070200) for one Mihile on the Knight's Qualification Exam (20320): 100 Pricklefaces
local advancement = require("lib/mihile_advancement")
local mihile = require("lib/mihile")

return {
	fields = { advancement.field.testingGrounds },
	returnField = mihile.field.ereve,
	timeLimit = mihile.examSeconds,
	showClock = true,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		user:message(`Defeat 100 Pricklefaces within {mihile.examSeconds // 60} minutes.`)
	end,
}
