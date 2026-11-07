--!strict
-- Checky (2151004), the Mechanic instructor in the Secret Plaza: the path is not open yet
local resistance = require("lib/resistance")

local mechanicPath = 23013
if user.job == resistance.job.citizen and resistance.isCompleted(user, resistance.quest.invitation) then
	npc:sayOk("Mechanics ride robots and handle machines with ease... But the Resistance is not training Mechanics yet. Talk to the other instructors about their paths for now.")
	return
end
if resistance.isStarted(user, mechanicPath) then
	npc:sayOk("The Resistance is not training Mechanics yet. Forfeit #bPath of a Mechanic#k in your Quest Window to choose another path.")
	return
end
npc:sayOk("Are you still wondering what kind of face is beneath this mask?")
