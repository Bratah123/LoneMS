--!strict
-- 59052 King Kobold Knockout: a solo copy of the King Kobold's lair
local stump = require("lib/beast_tamer_stump")

local rule = stump.kingKobold
local lair = stump.field.kingKoboldLair

return {
	fields = { lair },
	returnField = stump.field.koboldPrison,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId ~= lair or state.spawned == true then
			return
		end
		state.spawned = true
		instance:spawnMobs(lair, rule.mob, rule.x, rule.y)
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= rule.mob or fieldId ~= lair then
			return
		end
		instance:setTimer("leave", rule.leaveSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "leave" then
			instance:finish()
		end
	end,
}
