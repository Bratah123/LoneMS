--!strict
-- Nearby Edelstein Park Fountain (931050100) for one Demon Slayer or Avenger on Strange Beast (23210), then Mastema's fountain
local demon = require("lib/demon")

local searchSeconds = 10 * 60
-- The monster's death before the fountain field
local afterKillSeconds = 3

return {
	fields = { demon.field.fountain1 },
	returnField = demon.field.fountain2,
	timeLimit = searchSeconds,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == demon.mob.strangeMonster then
			instance:setTimer("found", afterKillSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "found" then
			instance:finish()
		end
	end,
}
