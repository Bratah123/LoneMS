--!strict
local evolution = require("lib/evolving_system")

if evolution.isTutorial(user) and quest:complete() then
	npc:sayOk("Warm-up complete. You received a monster skin core in Core Storage.")
	user:warp(evolution.lab)
end
