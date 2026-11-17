--!strict
-- Dolphin (2060010) at the Shipwrecked Ghost Ship (923020000), its only way out
if npc:askYesNo("This place is creepy. Shouldn't we go back now?") then
	require("lib/dimensional_mirror").leave(user, "seaOfFog")
end
