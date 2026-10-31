--!strict
-- Equip Tab 4 Slot Coupon (2430964), Item.wz spec script consume_2430964
local tab = 1
local slots = 4

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your Equip tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your Equip tab has grown by " .. slots .. " slots.")
