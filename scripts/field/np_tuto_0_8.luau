--!strict
-- Wrecked Airship 2 (552000040): the Jett comes to again, then the walk to node 0
local tutorial = require("lib/jett_tutorial")

-- Effect.wz DirectionNewPirate newPirate/wakeup2/0: wakeup1's two frames, seven of 180 ms, a 10 s hold
local wakeupMs = 11860

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginWalk(user)
user:forcedInput("none")
-- 795x600 frames centred at (397, 300): screen art, not an avatar effect
user:screenEffect(tutorial.effect("newPirate/wakeup2/0"))
user:delay(wakeupMs)
user:forcedInput("right")
