--!strict
-- Kyrin (9270089) in the Nautilus Bunkroom (552000050)
local tutorial = require("lib/jett_tutorial")

if not tutorial.isHandedOff(user) then
	npc:sayOk("You're up. How ya feeling? Any concussions? Fuzzy vision? Head injury rage?")
	return
end
npc:sayOk(tutorial.stretchYourLegsLine)
