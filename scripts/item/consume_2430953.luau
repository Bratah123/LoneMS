--!strict
-- Set-Up Tab 8 Slot Coupon (2430953), Item.wz spec script consume_2430953
local tab = 3
local slots = 8

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your Set-Up tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your Set-Up tab has grown by " .. slots .. " slots.")
