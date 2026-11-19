--!strict
local evolution = require("lib/evolving_system")

if evolution.isTutorial(user) then
	user:message("Talk to ESS and enter Link 1 for your warm-up.")
elseif evolution.isRun(user) then
	user:message("Choose a Link to begin training. Talk to ESS to disconnect.")
end
