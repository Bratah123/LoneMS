--!strict
-- 59196 Fight for the Missing 2: Bobo's back room 866600000, one copy per Beast Tamer
local labs = require("lib/beast_tamer_ossyria_labs")
local ossyria = require("lib/beast_tamer_ossyria")

local rule = labs.bobo
local hideout = ossyria.field.boboHideout
local bobo = ossyria.mob.bobo

return {
	fields = rule.fields,
	returnField = ossyria.field.boboRoom,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId ~= hideout or user.fieldId ~= fieldId or state.spawned == true then
			return
		end
		state.spawned = true
		instance:spawnMobs(hideout, bobo, rule.x, rule.y)
		user:message("Slavemaster Bobo cracks his whip. Defeat him and free the captives!")
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= bobo or fieldId ~= hideout or instance:mobCount(hideout, bobo) > 0 then
			return
		end
		instance:setTimer("freed", rule.freeSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "freed" then
			instance:warpAll(ossyria.field.freedScene)
		end
	end,
}
