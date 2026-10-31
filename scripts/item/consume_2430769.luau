--!strict
-- Use Tab 8 Slot Coupon (2430769), Item.wz spec script consume_2430769
local tab = 2
local slots = 8

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your Use tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your Use tab has grown by " .. slots .. " slots.")
