--!strict
-- The Temple of the past (927000100, 927000110) for one Demon Slayer on True Awakening (23215 / 23219)
local demon = require("lib/demon")

local fightSeconds = 20 * 60
-- The first form's death before the second room
local afterFirstSeconds = 3
local afterSecondSeconds = 5

local function isFirstForm(templateId: number): boolean
	return templateId == demon.mob.pastSelf1 or templateId == demon.mob.pastSelf1Twin
end

local function isSecondForm(templateId: number): boolean
	return templateId == demon.mob.pastSelf2 or templateId == demon.mob.pastSelf2Twin
end

return {
	fields = { demon.field.templeOfThePast1, demon.field.templeOfThePast2 },
	returnField = demon.field.secretPlaza,
	timeLimit = fightSeconds,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if isFirstForm(templateId) then
			instance:setTimer("firstForm", afterFirstSeconds)
		elseif isSecondForm(templateId) then
			instance:setTimer("secondForm", afterSecondSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "firstForm" then
			instance:warpAll(demon.field.templeOfThePast2)
		elseif name == "secondForm" then
			instance:finish()
		end
	end,
}
