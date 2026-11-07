--!strict
-- Scene Change 1 (927000080): texts 8 and 9, then the Commanders' meeting
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.enter(user, field, demon.event.past)
story.beginStill(user)
story.face(user, "left")
story.screen(user, "text8")
user:delay(500)
story.screen(user, "text9")
user:delay(3000)
story.moveOn(user, demon.field.corridor2)
