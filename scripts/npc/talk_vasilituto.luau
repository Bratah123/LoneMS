--!strict
-- Vasily (10305), Maple Road: Port (4000031), also opened by the portal
-- in00 (talkToVasili)
local island = require("lib/maple_island")

local state = user:questState(island.quest.readyToSail)
if state == island.kCompleted then
	if npc:askYesNo("Thanks to you, we're ready to set sail to Lith Harbor. Shall we board?") then
		user:warp(island.field.sangriLa, 0)
	end
elseif state == island.kStarted then
	if npc:askYesNo("Great! Just hop up those stairs over there to get to the monsters.") then
		user:warp(island.field.captainsCabin, 0)
	end
else
	npc:sayOk("It's not time to board yet. The key to success in everything, especially sailing, is being prepared.")
end
