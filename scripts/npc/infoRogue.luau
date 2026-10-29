--!strict
-- Dark Lord (10203), Maple Road: Split Road of Destiny (4000026). The
-- String.wz line, the class demo in its own field, then where the job
-- advancement is (Victoria Island)
local kDemoField = 1020400

npc:sayNext("Hey you! So you want to become a Thief?")
if npc:askYesNo("Would you like to see what a Thief can do?") then
	user:warp(kDemoField)
end
npc:sayOk("You can advance to Thief once you reach Victoria Island. Look for #bDark Lord in #m103000000##k.")
