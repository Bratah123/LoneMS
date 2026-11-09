--!strict
-- Drill Hall (130030105) for one Noblesse: a Training Tino of the skill lesson killed is replaced at once
local tutorial = require("lib/cygnus_tutorial")

local lesson = tutorial.lesson.elementalSlashTino

return {
	fields = { tutorial.field.drillHall2 },
	returnField = tutorial.field.drillHall2,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == lesson.mob then
			tutorial.refillLesson(instance, fieldId, lesson)
		end
	end,
}
