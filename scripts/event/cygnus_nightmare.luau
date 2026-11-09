--!strict
-- The Nightmare (913031001, 913031002) for one knight on The Nightmare (20893): the dream's Cygnus, then Ereve
local cygnus = require("lib/cygnus_advancement")

-- The pause after the dream's Cygnus falls before the knight wakes in Ereve
local awakeSeconds = 3

return {
	fields = { cygnus.field.nightmare, cygnus.field.nightmareFight },
	returnField = cygnus.field.ereve,
	timeLimit = 20 * 60,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == cygnus.mob.dreamCygnus and instance.state.awake == nil then
			instance.state.awake = true
			instance:setTimer("awake", awakeSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "awake" then
			instance:finish()
		end
	end,
}
