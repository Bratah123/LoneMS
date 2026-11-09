--!strict
-- Second Drill Hall (913001000) for one knight on a Knighthood Exam (20871-20875): its Map.wz Tigurus of Exam
local cygnus = require("lib/cygnus_advancement")

return {
	fields = { cygnus.field.secondDrillHall },
	returnField = cygnus.field.drillHallEntrance,
	timeLimit = 30 * 60,
}
