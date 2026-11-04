--!strict
-- Suri (1058000), Practice Place 2 (103050520): the Proof of Training of Spy Training 2 (2607)
local dualBlade = require("lib/dual_blade")

-- Suri's Map.wz spot on the top floor, and how close the user must stand to reach the seal
local suriX = -1173
local suriY = -226
local reachX = 200
local reachY = 60

local proof = dualBlade.item.proofOfTraining
if not dualBlade.isStarted(user, dualBlade.quest.spyTraining2) or user:hasItem(proof) then
	npc:sayOk("Coo coo!!")
	return
end
if math.abs(user.x - suriX) > reachX or math.abs(user.y - suriY) > reachY then
	npc:sayOk("(The Owl is too far away. Make your way to the far end of the practice place to reach it.)")
	return
end
if not user:gainItem(proof) then
	npc:sayOk("(The Owl holds out a seal, but you have no room for it in your Etc inventory.)")
	return
end
npc:sayOk("(The Owl passes you a seal, a look of utmost indifference on his face. Then it flaps its wings and shoos you away.)")
