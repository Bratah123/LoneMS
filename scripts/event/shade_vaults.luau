--!strict
-- 38051-38055: the Shade's copy of Phantom's three Secret Storage Rooms, kept by quest states
local maple = require("lib/shade_maple")
local shade = require("lib/shade")

return {
	fields = maple.vault.fields,
	returnField = shade.field.orbisVaultExit,
	timeLimit = maple.vault.timeLimit,
}
