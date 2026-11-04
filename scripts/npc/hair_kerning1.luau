--!strict
-- Don Giovanni (1052100), Kerning City Hair Salon: talk only, his hair salon is not built
local dualBlade = require("lib/dual_blade")

if dualBlade.isStarted(user, dualBlade.quest.helpingDonGiovanni) then
	npc:sayOk("Did you find the #bToy Plane#k for my son? They say the shops of the #bSecret Garden#k have everything.")
	return
end
npc:sayOk("Don't you feel super powerful when you have POWERFUL-looking hair?")
