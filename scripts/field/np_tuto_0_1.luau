--!strict
-- Node 0 of Space Station Hectare 1 (552000010): the pirateAttack demonstration, then on to node 1
local tutorial = require("lib/jett_tutorial")

-- Effect.wz DirectionNewPirate effect/tuto/pirateAttack: 6 frames of 200 ms
local pirateAttackMs = 1200

user:forcedInput("none")
user:showDirectionEffect(tutorial.effect("effect/tuto/pirateAttack"), pirateAttackMs, 0, 0)
user:delay(pirateAttackMs)
user:forcedInput("left")
