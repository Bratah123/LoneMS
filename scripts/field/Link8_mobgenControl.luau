--!strict
local evolution = require("lib/evolving_system")

if evolution.isRun(user) then
	field:setMobRespawn(false)
	field:removeMobs(9306003)
	field:removeMobs(9306008)
	field:removeMobs(9306206)
	field:removeMobs(9306207)
end
