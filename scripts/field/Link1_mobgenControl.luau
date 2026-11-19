--!strict
local evolution = require("lib/evolving_system")

if evolution.isRun(user) then
	field:setMobRespawn(false)
	field:removeMobs(9306000)
end
