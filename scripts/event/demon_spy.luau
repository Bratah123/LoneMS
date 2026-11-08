--!strict
-- Training Room Storage (931050200) for one Demon Slayer or Avenger on Black Wing Spy (23238)
local demon = require("lib/demon")

-- Ten minutes to find the spy, then a short wait after it falls
local searchSeconds = 10 * 60
local afterKillSeconds = 10

return {
	fields = { demon.field.trainingRoomStorage },
	returnField = demon.field.trainingRoomEntrance,
	timeLimit = searchSeconds,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == demon.mob.blackWingSpy then
			instance:setTimeLimit(afterKillSeconds)
		end
	end,
}
