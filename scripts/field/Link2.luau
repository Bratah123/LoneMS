--!strict
local evolution = require("lib/evolving_system")

if evolution.isRun(user) and user:questState(1822) == 1 and not evolution.disguised(user) then
	user:message("Your disguise is inactive. Forfeit and restart Disguise at ESS to attempt the course again.")
end
