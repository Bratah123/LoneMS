--!strict
-- Demon Slayer's Childhood Home (924020000): the burnt home, searched remains first, the pendant last
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.enter(user, field, demon.event.past)
demon.setStep(user, "home", "0")
demon.setStep(user, "homeBalloon", "0")
