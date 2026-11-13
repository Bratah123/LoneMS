--!strict
-- Road to the Mine 1 (931060030) for one Xenon on Getting Caught?! (23615): enter_23615 spawns the goon
local xenon = require("lib/xenon")

-- Ten minutes for the talk and the fight, then a short wait after the goon falls
local fightSeconds = 10 * 60
local afterKillSeconds = 10

return {
	fields = { xenon.field.caught },
	returnField = xenon.field.roadToTheMine,
	timeLimit = fightSeconds,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == xenon.mob.goon then
			instance:setTimeLimit(afterKillSeconds)
		end
	end,
}
