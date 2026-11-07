--!strict
-- Scene Change 0 (924020010): text 11, then Scene2, whose type 2 step moves the client to the burnt home
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.enter(user, field, demon.event.past)
story.beginStill(user)
story.face(user, "left")
user:delay(90)
story.screen(user, "text11")
user:delay(4000)
if not user:showReservedEffect(story.scene("Scene2")) then
	story.moveOn(user, demon.field.childhoodHome)
end
