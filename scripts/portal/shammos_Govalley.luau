--!strict
-- Ice Ravine Entrance (921120000), portal out00: enter Ice Cliff (921120700) with an Empty Bottle
local shammos = require("lib/shammos")

if user:itemCount(shammos.item.emptyBottle) < 1 then
	user:message("You need an Empty Bottle from Shammos before heading up the Ice Cliff.")
	return
end

user:warp(shammos.field.iceCliff, "in00")
