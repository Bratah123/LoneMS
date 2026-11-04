--!strict
-- The Pharmacy copy (910350200) for one user of Helping Nella with Her Problem (2614)
local dualBlade = require("lib/dual_blade")

return {
	fields = { dualBlade.field.pharmacyCopy },
	returnField = dualBlade.field.kerningCity,
	-- Ten minutes for the Stirges, then back to Kerning City
	timeLimit = 10 * 60,
}
