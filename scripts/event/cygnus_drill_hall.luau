--!strict
-- Drill Hall (130030103) for one Noblesse: a Training Tino killed in a lesson is replaced at once
local tutorial = require("lib/cygnus_tutorial")

local lesson = tutorial.lesson.tino

return {
	fields = { tutorial.field.drillHall },
	returnField = tutorial.field.drillHall,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == lesson.mob then
			tutorial.refillLesson(instance, fieldId, lesson)
		end
	end,
}
