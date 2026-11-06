--!strict
-- The Mirror of Desire's vision of 21202: Sir Blacksmith's shop and the Scarred Bears, for one Aran
local aran = require("lib/aran")

return {
	fields = { aran.field.blacksmithsShop, aran.field.outsideBlacksmithsShop },
	returnField = aran.field.mirrorCave,
	-- Fifteen minutes in the vision, then back to the Mirror Cave
	timeLimit = 15 * 60,
}
