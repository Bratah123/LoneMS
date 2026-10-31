--!strict
-- 4 Slot Coupon (2431761), Item.wz spec script consume_2431761
local slots = 4
local firstTab = 1
local lastTab = 4

local grew = false
for tab = firstTab, lastTab do
	grew = user:incInventorySlots(tab, slots) or grew
end
if not grew then
	npc:sayOk("Your inventory tabs are already at their maximum of 96 slots.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your inventory tabs have grown by up to " .. slots .. " slots.")
