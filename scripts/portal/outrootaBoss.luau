--!strict
local rootAbyss = require("lib/root_abyss")
local bosses = require("lib/root_abyss_bosses")

local lib = bosses.byField(user.fieldId)
if lib == nil then
	log(`{user.name} used outrootaBoss in field {user.fieldId}, which is no Root Abyss boss room`)
	return
end
rootAbyss.leaveBossRoom(user:speaker(rootAbyss.SECLUDED_DOOR), user, lib)
