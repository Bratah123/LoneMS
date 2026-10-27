--!strict
-- Maple Road (4000012 to 4000014), portal east00 to the next training field
local island = require("lib/maple_island")

if user.fieldId == island.field.dangerousForest then
	user:warp(island.field.amherst, 0)
else
	user:warp(user.fieldId + 1, 0)
end
