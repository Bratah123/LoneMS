--!strict
-- Puro (1200004) at Lith Harbor: the boat from Lith Harbor to Rien
local kFare = 800
local kPenguinPort = 140020300

if not npc:askYesNo(`Shall I take you to #bRien#k? The fare is #b{kFare} mesos#k.`) then
	npc:sayOk("Come back whenever you wish to go to Rien.")
	return
end
if user.money < kFare or not user:gainMoney(-kFare) then
	npc:sayOk(`You need #b{kFare} mesos#k for the boat.`)
	return
end
user:warp(kPenguinPort)
