--!strict
-- The Secret Place (807051100) for one Kanna on Fact or Fiction (57433): back to El Nath's in99
local kanna = require("lib/kanna")

return {
	fields = { kanna.field.secretPlace },
	returnField = kanna.field.elNath,
	returnPortal = kanna.elNathReturnPortal,
}
