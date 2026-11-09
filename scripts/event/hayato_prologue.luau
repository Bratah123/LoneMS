--!strict
-- The Hayato prologue (807100000-807100004 and 807100011) for one new Hayato: a relog wakes him up on the Unfamiliar Hillside
local hayato = require("lib/hayato")
local sengoku = require("lib/sengoku")

return {
	fields = hayato.prologueFields,
	returnField = sengoku.field.unfamiliarHillside,
}
