--!strict
-- Grendel the Really Old (10201), Maple Road: Split Road of Destiny (4000026). The
-- String.wz line, the class demo in its own field, then where the job
-- advancement is (Victoria Island)
local kDemoField = 1020200

npc:sayNext("Those who wish to become a Magician, follow me.")
if npc:askYesNo("Would you like to see what a Magician can do?") then
	user:warp(kDemoField)
end
npc:sayOk("You can advance to Magician once you reach Victoria Island. Look for #bGrendel the Really Old in #m101000000##k.")
