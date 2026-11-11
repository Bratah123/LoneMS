--!strict
-- Kyrin (9270089) in the Nautilus Bunkroom (552000050): the Jett wakes aboard the Nautilus
local tutorial = require("lib/jett_tutorial")

local me = { playerSpeaks = true }

if not tutorial.isHandedOff(user) then
	npc:sayOk("Rest a while longer. We'll talk when you can stand on your own two feet.")
	return
end
npc:sayNext("So you're finally awake. My crew pulled you out of that smoking wreck. You were out cold for days.")
npc:sayNext("I'm Kyrin, captain of the Nautilus. Wherever you came from, you're in Maple World now.")
npc:sayNext("Maple World... Burke took the core and left me for dead. All I have left is this broken fragment of it.", me)
npc:sayOk(`Then you'd better learn how things work around here before you go chasing anyone. Come and see me in the #b#m{tutorial.field.navigationRoom}##k when you're ready. It's across the deck, just out that door.`)
