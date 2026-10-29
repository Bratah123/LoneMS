--!strict
-- Dances with Balrog (10202), Maple Road: Split Road of Destiny (4000026). The
-- String.wz line, the class demo in its own field, then where the job
-- advancement is (Victoria Island)
local kDemoField = 1020100

npc:sayNext("Do you wish to know more about Warriors?")
if npc:askYesNo("Would you like to see what a Warrior can do?") then
	user:warp(kDemoField)
end
npc:sayOk("You can advance to Warrior once you reach Victoria Island. Look for #bDances with Balrog in #m102000000##k.")
