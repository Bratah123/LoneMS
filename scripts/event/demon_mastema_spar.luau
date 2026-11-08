--!strict
-- Alternate Edelstein Park (931050120) for one Demon Slayer or Avenger sparring with Mastema's copy (23214 / 23218)
local demon = require("lib/demon")

local sparSeconds = 10 * 60
local afterKillSeconds = 3

return {
	fields = { demon.field.alternatePark },
	returnField = demon.field.fountain2,
	timeLimit = sparSeconds,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == demon.mob.mastema or templateId == demon.mob.mastemaTwin then
			instance:setTimer("sparred", afterKillSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "sparred" then
			instance:finish()
		end
	end,
}
