--!strict
-- The Oda hideout behind Spiruna's house (807050100) for one Hayato on The Touch of Oda 1 (57133): back to her in00
local hayato = require("lib/hayato")

return {
	fields = { hayato.field.odaHideout },
	returnField = hayato.field.spirunasHouse,
	returnPortal = hayato.spirunaReturnPortal,
}
