--!strict
-- Mu Young's Storage (1058003), Mu Young's Storage (910510700): the keepsake of Tristan's Keepsake (2635)
local dualBlade = require("lib/dual_blade")

local keepsake = dualBlade.item.tristansKeepsake
if not dualBlade.isStarted(user, dualBlade.quest.tristansKeepsake) or user:hasItem(keepsake) then
	npc:sayOk("(Barrels full of stuff... Looks like Mu Young is one unorganized fellow.)")
	return
end
if not user:gainItem(keepsake) then
	npc:sayOk("(You have no room for the keepsake in your Etc inventory.)")
	return
end
npc:sayOk("(Under a pile of junk you find Tristan's Keepsake. Someone has been through these barrels before you...)")
