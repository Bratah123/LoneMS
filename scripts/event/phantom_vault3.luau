--!strict
-- The Ariant Treasure Vault (915010100 / 915010101) for one Phantom on its 3rd job, with its Dust Dwarves
local phantom = require("lib/phantom")

return {
	fields = { phantom.field.ariantVaultEntrance, phantom.field.ariantVault },
	returnField = phantom.field.overlookedArea,
	timeLimit = phantom.kVaultSeconds,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if fieldId ~= phantom.field.ariantVaultEntrance or instance.state.dwarves ~= nil then
			return
		end
		if not phantom.isStarted(user, phantom.quest.theLowdown) then
			return
		end
		instance.state.dwarves = true
		for _, x in phantom.dustDwarfX do
			instance:spawnMobs(fieldId, phantom.mob.dustDwarf, x, phantom.kVaultFloorY)
		end
	end,
}
