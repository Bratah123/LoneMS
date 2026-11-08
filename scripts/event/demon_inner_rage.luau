--!strict
-- Innerscape (924020020) for one Demon Avenger on Calm Before the Storm (23221); leaving, a death or a logout empties and ends it
local demon = require("lib/demon")

local fightSeconds = 20 * 60

return {
	fields = { demon.field.innerscape },
	returnField = demon.field.secretPlaza,
	timeLimit = fightSeconds,
}
