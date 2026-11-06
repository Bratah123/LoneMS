--!strict
-- Dead End Forest (914000300) east00: with the child, the way back to the ark, else Burning Forest 3
local aran = require("lib/aran")

if user:hasItem(aran.item.lostChild) then
	user:warp(aran.field.burningForestBack3, "west00")
end
user:warp(aran.field.burningForest3, "west00")
