--!strict
-- Towards Maple Island (3000000) for one new Cannoneer: the voyage and Balrog's attack
local cannoneer = require("lib/cannoneer")

return {
	fields = { cannoneer.field.ship },
	-- 3000000's forcedReturn, where a relog lands too
	returnField = cannoneer.field.shallowBeach,
	-- The scene and the Skipper's talk take a minute; past this the user wakes on the beach
	timeLimit = 10 * 60,
}
