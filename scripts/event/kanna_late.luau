--!strict
-- Honnou-ji past the Southern Gates (807050501-807050505) for one Kanna of The Demon's Lair 1-3 (57454-57456)
local kannaJob = require("lib/kanna_advancement")

local field = kannaJob.field
-- portal in00 of the Southern Gates, where q57158p stands
local southernGatesIn00 = 2

return {
	fields = { field.southernGrounds, field.templePlaza, field.hayatoTemple, field.temple, field.templeAftermath },
	returnField = field.southernGates,
	returnPortal = southernGatesIn00,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if fieldId == field.templeAftermath then
			instance:setTimer("aftermath", kannaJob.templeAftermathSeconds)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == kannaJob.mob.takigawa then
			instance:setTimer("takigawa", kannaJob.takigawaDefeatedSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == "takigawa" then
			instance:warpAll(field.templeAftermath)
		elseif name == "aftermath" then
			instance:finish()
		end
	end,
}
