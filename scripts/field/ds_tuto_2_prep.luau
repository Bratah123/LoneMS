--!strict
-- Black Mage's Main Corridor 1 (927000020): Arkarium blocks the way, the commander's five battle skills
local demon = require("lib/demon")
local story = require("lib/demon_story")

local arkariumX, arkariumY = 550, 50

story.enter(user, field, demon.event.past)
demon.setStep(user, "guards", "0")
story.appear(field, demon.npc.arkarium, arkariumX, arkariumY)
demon.startHelper(user, demon.quest.objectCheck4)
story.teachLykaSkills(user)
