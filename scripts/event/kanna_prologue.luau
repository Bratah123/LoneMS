--!strict
-- The Kanna prologue (807100100-807100112) for one new Kanna: a relog wakes her up on the Unfamiliar Hillside
local kanna = require("lib/kanna")
local sengoku = require("lib/sengoku")

return {
	fields = kanna.prologueFields,
	returnField = sengoku.field.unfamiliarHillside,
}
