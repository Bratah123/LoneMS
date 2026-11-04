--!strict
-- Basic Training 3 (2603), end script, Shiba (1057000). Ryden then offers 2604 himself
local dualBlade = require("lib/dual_blade")

npc:sayNext("Slow. Much, much too slow. Like a wilting leaf... Are you sure you have what it takes to learn to dual-wield?")
npc:sayNextPrev("My insults slide like rain off your back... Hey, Ryden! What's with the new recruit?")
if quest.state == dualBlade.kStarted and not quest:complete() then
	return
end
dualBlade.offerCalmAndCollected(npc:speaker(dualBlade.npc.ryden), user)
