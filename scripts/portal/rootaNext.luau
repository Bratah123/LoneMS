--!strict
local rootAbyss = require("lib/root_abyss")
local bosses = require("lib/root_abyss_bosses")

local lib = bosses.byField(user.fieldId)
if lib == nil then
	log(`{user.name} used rootaNext in field {user.fieldId}, which is no Root Abyss garden`)
	return
end
rootAbyss.gardenNext(user, lib, portal)
