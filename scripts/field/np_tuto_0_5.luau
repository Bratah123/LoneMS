--!strict
-- Wrecked Airship 1 (552000030): the Jett wakes in the wreck, then the walk to node 0
local tutorial = require("lib/jett_tutorial")

-- Effect.wz DirectionNewPirate newPirate/wakeup1/0: two 300 ms frames and the first again
local wakeupMs = 900

if not tutorial.isTutorialJett(user) or tutorial.hasDone(user, tutorial.wreckKey) then
	return
end
tutorial.beginWalk(user)
user:forcedInput("none")
-- 795x600 frames centred at (397, 300): screen art, not an avatar effect
user:screenEffect(tutorial.effect("newPirate/wakeup1/0"))
user:delay(wakeupMs)
user:forcedInput("right")
