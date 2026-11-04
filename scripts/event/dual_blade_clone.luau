--!strict
-- The Hideout copy (910350240) where one user fights the Dark Lord's Clone (A Difficult Decision 2643)
local dualBlade = require("lib/dual_blade")

return {
	fields = { dualBlade.field.cloneHideout },
	returnField = dualBlade.field.kerningCity,
	-- Ten minutes for the clone and the Dark Lord's answer, then back to Kerning City
	timeLimit = 10 * 60,
}
