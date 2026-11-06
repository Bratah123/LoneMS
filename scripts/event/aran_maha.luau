--!strict
-- Battle Against Maha (914020000) of 21401: one Uncontrollable Maha (Map.wz mobTime -1) for one Aran
local aran = require("lib/aran")

-- Time left to walk out once the rage is tamed, before the instance returns the user to Rien
local calmSeconds = 30

return {
	fields = { aran.field.battleAgainstMaha },
	returnField = aran.field.rien,
	-- Twenty minutes for the fight, then back to Rien
	timeLimit = 20 * 60,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
		if templateId == aran.mob.uncontrollableMaha and instance.state.tamed == nil then
			instance.state.tamed = true
			instance:setTimeLimit(calmSeconds)
		end
	end,
}
