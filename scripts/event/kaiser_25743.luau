--!strict
-- 25743: the ransacked West Sanctum and its copy after the scene
local pantheon = require("lib/kaiser_pantheon")

return {
	fields = { pantheon.field.westSanctumScene, pantheon.field.westSanctumRansacked },
	returnField = pantheon.field.westSanctum,
	-- Ten minutes for the scene and the walk out
	timeLimit = 10 * 60,
}
