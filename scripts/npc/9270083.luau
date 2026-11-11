--!strict
-- Burke (9270083) at the out00 door of Space Station Hectare 1 (552000010), spawned by np_tuto_0_0
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	npc:sayOk("Keep moving, partner. We don't have all day.")
	return
end
if tutorial.finishGuards(npc, user) then
	user:warp(tutorial.field.keyKeepersRoom)
end
