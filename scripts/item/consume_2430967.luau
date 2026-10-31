--!strict
-- ETC Tab 4 Slot Coupon (2430967), Item.wz spec script consume_2430967
local tab = 4
local slots = 4

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your ETC tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your ETC tab has grown by " .. slots .. " slots.")
