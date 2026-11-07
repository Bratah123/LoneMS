--!strict
-- Neglected Rocky Mountain (931000000), the Citizen start field: anyone past the hide-and-seek goes to Edelstein
local resistance = require("lib/resistance")

if not resistance.inTutorial(user) then
	user:warp(resistance.field.edelstein, resistance.edelsteinArrival)
end
