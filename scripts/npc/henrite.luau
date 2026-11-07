--!strict
-- Brighton (2151001), the Battle Mage instructor in the Secret Plaza: the path is not open yet
local resistance = require("lib/resistance")

local battleMagePath = 23011
if user.job == resistance.job.citizen and resistance.isCompleted(user, resistance.quest.invitation) then
	npc:sayOk("A Battle Mage stands on the front line, magic in hand... But the Resistance is not training Battle Mages yet. Talk to the other instructors about their paths for now.")
	return
end
if resistance.isStarted(user, battleMagePath) then
	npc:sayOk("The Resistance is not training Battle Mages yet. Forfeit #bPath of the Battle Mage#k in your Quest Window to choose another path.")
	return
end
npc:sayOk("Well... I'm not really that good with words, you see... I'm not the best person to hang around with.")
