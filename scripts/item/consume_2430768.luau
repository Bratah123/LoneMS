--!strict
-- Equip Tab 8 Slot Coupon (2430768), Item.wz spec script consume_2430768
local tab = 1
local slots = 8

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your Equip tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your Equip tab has grown by " .. slots .. " slots.")
