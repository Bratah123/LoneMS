--!strict
-- Set-up Tab 4 Slot Coupon (2430966), Item.wz spec script consume_2430966
local tab = 3
local slots = 4

if not user:incInventorySlots(tab, slots) then
	npc:sayOk("Your Set-up tab is already at its maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your Set-up tab has grown by " .. slots .. " slots.")
