--!strict
-- Lion King's Castle copy of 38074 / 38075 (921110300, 921110301)
local advancement = require("lib/shade_advancement")
local shade = require("lib/shade")

-- 211060000 portal 4, east00, the castle door
local kCastleDoorPortal = 4

return {
	fields = { shade.field.castleEntrance, shade.field.castleWall },
	returnField = shade.field.desolateMoor,
	returnPortal = kCastleDoorPortal,
	onEnter = function(instance: Instance, user: User, fieldId: number)
		advancement.timeCapsuleEnter(instance, user, fieldId)
	end,
}
