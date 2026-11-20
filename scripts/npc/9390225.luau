--!strict
-- Tepes (9390225) on a voyage deck: ends the voyage early

if not user.inVoyage then
	npc:sayOk("Fair winds to you. The sea is calm today.")
	return
end

if npc:askYesNo("Turn the ship around? The goods aboard are lost, but the Denaros you paid come back to you.") then
	user:retreatVoyage()
end
