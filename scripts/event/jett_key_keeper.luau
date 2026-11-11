--!strict
-- Key Keeper's Room (552000021) for one new Jett: the Key Keeper in a copy of the user's own
local tutorial = require("lib/jett_tutorial")

return {
	fields = { tutorial.field.keyKeepersRoom },
	-- 552000021's returnMap: a relog lands in the shared room, whose script opens a new copy
	returnField = tutorial.field.keyKeepersRoom,
}
