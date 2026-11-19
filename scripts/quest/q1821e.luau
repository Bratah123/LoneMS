--!strict
local evolution = require("lib/evolving_system")

if evolution.isRun(user) and quest:complete() then
	npc:sayOk("Memory chip data acquired. Speak to ESS to activate your disguise.")
end
