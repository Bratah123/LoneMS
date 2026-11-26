--!strict
-- Interdimensional Portal (9020010), hidden in the data: leaves the run when one is open
if user.partyQuest == nil then
	npc:sayOk("The portal is silent.")
	return
end
if npc:askYesNo("Step through the portal and leave the Dimension Invasion?") then
	user:leaveInstance()
end
