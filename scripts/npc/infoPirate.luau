--!strict
-- Kyrin (10204), Maple Road: Split Road of Destiny (4000026). The
-- String.wz line, the class demo in its own field, then where the job
-- advancement is (Victoria Island)
local kDemoField = 1020500

npc:sayNext("Not everyone can become a Pirate!")
if npc:askYesNo("Would you like to see what a Pirate can do?") then
	user:warp(kDemoField)
end
npc:sayOk("You can advance to Pirate once you reach Victoria Island. Look for #bKyrin in #m120000000##k.")
