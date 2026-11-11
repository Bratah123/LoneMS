--!strict
-- Black Barrier Cave (552000074), Tracking Down the Sender (53251): Baroq and his henchmen (53252) in a copy of the user's own
local jett = require("lib/jett")

-- On the Map.wz floor at y 55, between the two directionInfo nodes
local baroqX, baroqY = 560, 55
local henchmenX = { 180, 330, 460, 680, 790, 880 }
local spawnY = 43

local tracking = user:quest(jett.quest.trackingSender)
if tracking.state ~= jett.kStarted or user.job ~= jett.job.jett3 then
	return
end
jett.enterSolo(user, field.id, jett.event.barrier)
local bunnies = user:quest(jett.quest.bunnyBattlers)
if bunnies.state == jett.kCompleted then
	jett.walkToBurke(user)
	return
end
if bunnies.state == jett.kNotStarted and not bunnies:forceStart(jett.npc.baroq) then
	log(`[Jett] character {user.id} could not start quest {jett.quest.bunnyBattlers}`)
	return
end
if field:findNpc(jett.npc.baroq) == 0 then
	field:spawnNpc(jett.npc.baroq, baroqX, baroqY)
end
if field:mobCount(jett.mob.henchman) == 0 then
	for _, x in henchmenX do
		field:spawnMobs(jett.mob.henchman, x, spawnY)
	end
end
local baroq = user:speaker(jett.npc.baroq)
baroq:sayNext("Well, well. Burke's little stray, right on time. Did you really think that letter was an invitation?")
baroq:sayOk("Bunny Battlers, get 'em! Nobody takes Burke's bait and walks out of here!")
