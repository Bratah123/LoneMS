--!strict
-- Athena Pierce (10200), Maple Road: Split Road of Destiny (4000026). The
-- String.wz line, the class demo in its own field, then where the job
-- advancement is (Victoria Island)
local kDemoField = 1020300

npc:sayNext("Do you wish to learn the way of the Bowman?")
if npc:askYesNo("Would you like to see what a Bowman can do?") then
	user:warp(kDemoField)
end
npc:sayOk("You can advance to Bowman once you reach Victoria Island. Look for #bAthena Pierce in #m100000000##k.")
