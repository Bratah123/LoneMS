--!strict
-- Black Barrier Cave (552000070), Secret Rendezvous (53244): Burke waits at the far end, the walk to node 0
local direction = require("lib/direction")
local jett = require("lib/jett")

-- On the Map.wz floor at y 55, past node 1 (91, 43), facing the user
local burkeX, burkeY = -150, 55

if not jett.isStarted(user, jett.quest.rendezvous) or user:quest(jett.quest.rendezvousRecord).record == jett.recordDone then
	return
end
jett.enterSolo(user, field.id, jett.event.rendezvous)
if field:findNpc(jett.npc.burke) == 0 then
	field:spawnNpc(jett.npc.burke, burkeX, burkeY, { flip = true })
end
direction.begin(user, { lock = false })
user:forcedInput("left")
