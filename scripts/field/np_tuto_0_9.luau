--!strict
-- Nautilus Bunkroom (552000050): the tutorial ends, level 10 and the Core Fragment, then Kyrin talks
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
if tutorial.handOff(user) then
	user:openNpc(tutorial.npc.bunkroomKyrin)
end
