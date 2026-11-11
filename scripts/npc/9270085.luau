--!strict
-- Master Key Container (9270085) in the Key Keeper's Room (552000021): ends 53247, then Hectare 2
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	npc:sayOk("The container is empty.")
	return
end
if tutorial.openMasterKey(npc, user) then
	user:warp(tutorial.field.hectare2Entrance)
end
