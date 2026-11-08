--!strict
-- The Orbis Treasure Vault (915010000 / 915010001) for one Phantom on its 2nd job
local phantom = require("lib/phantom")

return {
	fields = { phantom.field.orbisVaultEntrance, phantom.field.orbisVault },
	returnField = phantom.field.smallPark,
	timeLimit = phantom.kVaultSeconds,
}
