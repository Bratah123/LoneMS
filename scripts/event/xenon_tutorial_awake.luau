--!strict
-- The Xenon tutorial's awakening and final test (931050930, 931050940) for one new Xenon
local tutorial = require("lib/xenon_tutorial")

local part = tutorial.parts.awake

-- Seconds the destroyed hologram stays on screen before the silo is left
local testedSeconds = 2

return {
	fields = part.fields,
	returnField = part.returnField,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId ~= tutorial.mob.hologram or fieldId ~= tutorial.field.finalTest then
			return
		end
		instance:setTimer("tested", testedSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if name ~= "tested" then
			return
		end
		for _, characterId in instance:members() do
			instance:warp(characterId, tutorial.field.laboratory)
		end
	end,
}
