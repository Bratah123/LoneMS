--!strict
local rootAbyss = require("lib/root_abyss")

if user.fieldId == rootAbyss.HUB then
	require("lib/dimensional_mirror").leave(user, "rootAbyss")
	return
end
local lib, mode = require("lib/root_abyss_bosses").byField(user.fieldId)
if lib == nil or mode == nil or not rootAbyss.isGarden(mode, user.fieldId) then
	log(`{user.name} used rootabyssOut in field {user.fieldId}, which is neither Colossal Root nor a Root Abyss garden`)
	return
end
rootAbyss.leaveGarden(user:speaker(0), user)
