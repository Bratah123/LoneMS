--!strict
-- Demonslayer Logo (931050310), a new Demon's first field: the logo, then the Temple of Time
local demon = require("lib/demon")
local story = require("lib/demon_story")

-- Effect.wz Direction6 effect/tuto/demonLogo plays 4200 + 2100 ms
local logoMs = 6400

if not demon.isTutorialDemon(user) then
	user:warp(demon.field.secretPlaza)
end
story.beginStill(user)
user:showReservedEffect(story.scene("SceneLogo"))
user:delay(logoMs)
story.moveOn(user, demon.field.corridor1)
