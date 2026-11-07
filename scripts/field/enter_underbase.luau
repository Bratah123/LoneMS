--!strict
-- Secret Plaza (310010000), every entry: Mastema the cat for her Demon Slayer, Claudine for an invited Citizen
local demon = require("lib/demon")
local resistance = require("lib/resistance")

if demon.isSlayer(user) and demon.isCompleted(user, demon.quest.monstersIdentity) then
	demon.showMastema(user, demon.npc.mastemaCat)
end
if user.job == resistance.job.citizen and resistance.isStarted(user, resistance.quest.invitation)
	and not user:hasItem(resistance.item.invitation)
then
	user:openNpc(resistance.npc.claudine)
end
