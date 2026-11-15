--!strict
-- Puro (1200003) at Penguin Port: the boat from Rien to Lith Harbor
local kFare = 800
local kLithHarbor = 104000000

if require("lib/shade_maple").puro(npc, user) then
	return
end
if not npc:askYesNo(`Shall I take you to #bLith Harbor#k on Victoria Island? The fare is #b{kFare} mesos#k.`) then
	npc:sayOk("Come back whenever you wish to leave Rien.")
	return
end
if user.money < kFare or not user:gainMoney(-kFare) then
	npc:sayOk(`You need #b{kFare} mesos#k for the boat.`)
	return
end
user:warp(kLithHarbor)
