--!strict
-- Battle Playback (931050300): the battle with the Black Mage, DemonSlayer1.avi male or DemonSlayer2.avi female
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.enter(user, field, demon.event.present)
story.beginStill(user)
user:playVideo(if user.gender == 1 then "DemonSlayer2.avi" else "DemonSlayer1.avi")
story.moveOn(user, demon.field.extractionRoom1)
