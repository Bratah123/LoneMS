--!strict
-- The Leafre Treasure Vault (915010200 / 915010201) for one Phantom on its 4th job
local phantom = require("lib/phantom")

return {
	fields = { phantom.field.leafreVaultEntrance, phantom.field.leafreVault },
	returnField = phantom.field.lushForest,
	timeLimit = phantom.kVaultSeconds,
}
