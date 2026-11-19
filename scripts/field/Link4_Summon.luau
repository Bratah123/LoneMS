--!strict
local evolution = require("lib/evolving_system")

if evolution.isRun(user) and field:mobCount(9306006) == 0 then
	field:spawnMobs(9306006, user.x, user.y)
end
