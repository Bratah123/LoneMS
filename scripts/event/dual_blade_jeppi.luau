--!strict
-- Jeppi's Hideout (910100200) for one user of The Kerning City Book Store Owner 2 (2631)
local dualBlade = require("lib/dual_blade")

return {
	fields = { dualBlade.field.jeppisHideout },
	returnField = dualBlade.field.giantTree,
	-- Fifteen minutes for the Dark Disciples and Jeppi's story, then back to the Giant Tree
	timeLimit = 15 * 60,
}
