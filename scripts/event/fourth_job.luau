--!strict
-- The explorer 4th job test: a private Manon's Forest and Griffey's Forest,
-- entered from Harmonia with the party standing next to the user
local advancement = require("lib/job_advancement")

return {
	fields = { advancement.field.manonsForest, advancement.field.griffeysForest },
	returnField = advancement.field.leafre,
	-- An hour for both bosses, then back to Leafre
	timeLimit = 60 * 60,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == advancement.mob.manon then
			instance.state.manon = true
		elseif templateId == advancement.mob.griffey then
			instance.state.griffey = true
		end
	end,
}