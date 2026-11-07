--!strict
-- The 1st job room (931050040): the commander walks on alone to think, to node 0
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.enter(user, field, demon.event.present)
story.begin(user)
user:forcedInput("right")
