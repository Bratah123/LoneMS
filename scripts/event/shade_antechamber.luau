--!strict
-- Black Mage's Antechamber copy of 38067 / 38068 (927030060, 927030070)
local advancement = require("lib/shade_advancement")
local shade = require("lib/shade")

-- 270000000 portal 7, in02, the Gate of the Present
local kGatePortal = 7

return {
	fields = { shade.field.antechamber, shade.field.innerTemple },
	returnField = shade.field.threeDoors,
	returnPortal = kGatePortal,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		advancement.antechamberOnEnter(instance, user, fieldId)
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		advancement.antechamberOnMobDie(instance, templateId, fieldId)
	end,
	onTimer = function(instance: Instance, name: string)
		advancement.antechamberOnTimer(instance, name)
	end,
}
