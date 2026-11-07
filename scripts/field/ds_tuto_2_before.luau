--!strict
-- Scene Change 2 (927000081): texts 13 and 14, then the Black Mage's corridor
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.enter(user, field, demon.event.past)
story.beginStill(user)
story.face(user, "left")
story.screen(user, "text13")
user:delay(500)
story.screen(user, "text14")
user:delay(4000)
story.moveOn(user, demon.field.mainCorridor1)
