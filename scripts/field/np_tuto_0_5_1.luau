--!strict
-- Node 0 of Wrecked Airship 1 (552000030): the Jett's thoughts in the wreck, once
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

user:forcedInput("none")
tutorial.balloons(user, "balloonMsg1", tutorial.balloonMsg1Delays)
tutorial.markDone(user, tutorial.wreckKey)
direction.finish(user)
