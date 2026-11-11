--!strict
-- Node 1 of Space Station Hectare 1 (552000010): the guards attack, Defeat the Guards! (53245) is on
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

-- Effect.wz DirectionNewPirate effect/tuto/monAttack0 / 1: 1000 ms blank, then the strike frames
local monAttackMs = 7810
local monAttackShownMs = 1540
-- newPirate/attack_tuto: 5 frames of 180 ms
local attackHintMs = 900
-- The strikes land where the guards appear, left of the player
local monAttackX = -150

user:forcedInput("none")
user:showDirectionEffect(tutorial.effect("effect/tuto/monAttack0"), monAttackMs, monAttackX, 0)
user:showDirectionEffect(tutorial.effect("effect/tuto/monAttack1"), monAttackMs, monAttackX, 0)
user:delay(monAttackShownMs)
tutorial.spawnGuards(user, field)
tutorial.talk(user, { tutorial.me(tutorial.guardsLeftLine) })
user:showDirectionEffect(tutorial.effect("newPirate/attack_tuto"), attackHintMs, 0, 0)
direction.finish(user)
