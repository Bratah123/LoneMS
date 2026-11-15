--!strict
-- The Shade's tiger fight: Old Tigers (940200040), Tiger Chief (940200050)
local story = require("lib/shade_story")

return {
	fields = { 940200040, 940200050 },
	returnField = 410000000,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		story.tigersEntered(instance, user, fieldId)
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		story.tigersMobDied(instance, templateId, fieldId)
	end,
	onTimer = function(instance: Instance, name: string)
		story.tigersTimer(instance, name)
	end,
}
