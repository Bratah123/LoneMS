--!strict
-- Rocket Start (912060200) for one Cannoneer of The Great Escape! (2568): the walk into the cannon
local cannoneer = require("lib/cannoneer")

return {
	fields = { cannoneer.field.rocketStart },
	-- 912060200's forcedReturn, where 2568 ends
	returnField = cannoneer.field.bedroom,
	-- The walk takes seconds; past this the user lands in the Bedroom
	timeLimit = 5 * 60,
}
