--!strict
-- 38058 Luminous Reunion: the Shade's copy of Lania's forest, its Lupins and her home
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

local rule = maple.lupin
local lupin = shade.mob.lupin
local forest = shade.field.forest

return {
	fields = rule.fields,
	returnField = shade.field.ellinia,
	timeLimit = rule.timeLimit,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId ~= forest or state.spawned == true then
			return
		end
		state.spawned = true
		for _, x in rule.x do
			instance:spawnMobs(forest, lupin, x, rule.y)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= lupin or fieldId ~= forest or instance:mobCount(forest, lupin) > 0 then
			return
		end
		instance:setTimer("home", rule.homeSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "home" then
			instance:warpAll(shade.field.laniaHome)
		end
	end,
}
