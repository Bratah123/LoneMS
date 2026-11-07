--!strict
-- Behind the Mine (931000030): J waits to talk, a finished Citizen is sent on to Edelstein
local resistance = require("lib/resistance")

if not resistance.inTutorial(user) then
	user:warp(resistance.field.edelstein, resistance.edelsteinArrival)
end
