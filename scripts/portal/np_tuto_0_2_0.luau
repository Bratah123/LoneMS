--!strict
-- Space Station Hectare 1 (552000010) out00: the Key Keeper's Room once the guards are down (53245)
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.finishGuards(user:speaker(tutorial.npc.burke), user) then
	user:warp(tutorial.field.keyKeepersRoom)
end
