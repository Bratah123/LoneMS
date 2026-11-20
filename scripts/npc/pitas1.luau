--!strict
-- Tepes (9390254) on the Merchant Union deck: leaves the voyage early

if not user.inVoyage then
	npc:sayOk("Fair winds to you. The sea is calm today.")
	return
end

if npc:askYesNo("Leave the Merchant Union voyage? The run ends for your whole party and earns nothing.") then
	user:retreatVoyage()
end
