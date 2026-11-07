--!strict
-- Schiller (2159100) on the 2nd job air field (931000100): he remembers the player, then fights as mob 9001031
local resistance = require("lib/resistance")

local field = user.field
resistance.talk(npc, {
	"Oh my, what's this? I gave specific instructions to make sure no one else used the airport at this time. But I say, are you a member of the Resistance?",
	{ me = "#b(You are surprised Schiller doesn't immediately recognize you. You certainly remember him.)#k" },
	"Come to think of it. You do look familiar... Where have I seen you before?",
	{ me = "I couldn't fight you the last time we met, but I plan to fix that today." },
})
npc:sayNextPrev("You! I remember now! You stole that one test subject! Do you have any idea how much I suffered because of that? I was demoted... five times! Now I'm stuck doing menial jobs like this. Time for you to pay... oh yes.")
if user.instanceId == resistance.kSharedInstance or field:mobCount(resistance.mob.schiller) > 0 then
	return
end
field:spawnMobs(resistance.mob.schiller, resistance.schillerMobX, resistance.schillerY)
field:removeNpc(field:findNpc(resistance.npc.schillerAirField))
