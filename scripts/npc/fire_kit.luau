--!strict
-- Ignition Device (1096010), Other Side of Coco Island (3000500): the part of Replacement Part (2566)
local cannoneer = require("lib/cannoneer")

local device = cannoneer.item.ignitionDevice

if not cannoneer.isStarted(user, cannoneer.quest.replacementPart) then
	npc:sayOk("(A strange metal device lies in the sand. It looks like part of a cannon.)")
	return
end
if user:hasItem(device) then
	npc:sayOk(`(You already have the #b#t{device}##k. Bring it back to Cutter.)`)
	return
end
if not user:gainItem(device) then
	npc:sayOk("(You try to pick up the device, but your Etc inventory is full.)")
	return
end
npc:sayOk(`(You picked up the #b#t{device}##k. Bring it back to Cutter in the #m{cannoneer.field.survivorsHut}#.)`)
