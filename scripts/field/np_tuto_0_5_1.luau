--!strict
-- Node 0 of Wrecked Airship 1 (552000030): np_tuto_0_5 plays the whole wake-up, so the walk just goes on
local tutorial = require("lib/jett_tutorial")

if tutorial.hasDone(user, tutorial.wreckKey) then
	return
end
user:forcedInput("none")
