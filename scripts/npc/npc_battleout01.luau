--!strict
-- Stalinko (9390430), Npc.wz script npc_battleout01 in the arenas: back to the waiting room
if npc:askYesNo("Leaving the arena? You'll be taken back to the waiting room.") then
	require("lib/beast_tamer_tournament").leaveArena(user)
end
