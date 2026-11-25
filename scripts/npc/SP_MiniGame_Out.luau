--!strict
-- Furball (1540206) on every game exit map: back to the Star Arena floor the game was played from

if npc:askYesNo("Would you like to go to the Star Arena?") then
	user:returnToStarArena()
end
