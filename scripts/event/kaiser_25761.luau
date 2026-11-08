--!strict
-- A Short Goodbye (25761): the East Pantheon Border with Tear
local pantheon = require("lib/kaiser_pantheon")

return {
	fields = { pantheon.field.eastBorderFarewell },
	returnField = pantheon.field.pantheon,
	-- Five minutes for the scene, then back to Pantheon
	timeLimit = 5 * 60,
}
