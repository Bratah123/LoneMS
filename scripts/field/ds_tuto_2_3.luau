--!strict
-- Node 0 of Black Mage's Main Corridor 2 (927000070): through the gate, the white light, the battle playback
local demon = require("lib/demon")
local story = require("lib/demon_story")

story.screen(user, "whiteOut")
user:delay(1950)
demon.finishHelper(user, demon.quest.objectCheck3)
story.moveOn(user, demon.field.battlePlayback)
