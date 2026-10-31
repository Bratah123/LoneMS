--!strict
-- Etc Tab 8 Slot Coupon (2430954), Item.wz spec script consume_2430954
local tab = 4
local slots = 8

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your Etc tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your Etc tab has grown by " .. slots .. " slots.")
