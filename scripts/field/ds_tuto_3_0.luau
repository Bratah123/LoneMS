--!strict
-- Extraction Room 1 (931050000): the commander wakes in the Black Wings' egg and breaks out with Ctrl taps
local demon = require("lib/demon")
local story = require("lib/demon_story")

-- The client's egg act of the Ctrl pattern
local eggPatternAct = 2
local wallLine = "Tap the Control Key repeatedly to break the wall."

local function thought(text: string)
	story.talk(user, { { player = true, text = text } })
end

local function thoughtBalloon(name: string, x: number)
	user:showDirectionEffect(story.effect(name), 2000, x, 50, { z = 10 })
	user:delay(2000)
end

local function breakWall(crack: string?)
	user:progressMessage(wallLine)
	user:showDirectionEffect(story.effect("guide1/0"), 3000, 0, -100, { z = 20 })
	if crack ~= nil then
		user:showDirectionEffect(story.effect(crack), 6600, 0, 0)
	end
	story.tapControl(user, eggPatternAct)
	story.sound(user, "punch")
	story.sound(user, "crackEgg")
end

story.enter(user, field, demon.event.present)
story.begin(user)
story.growToFirstJob(user)
user:delay(3000)
story.screen(user, "text12")
user:delay(5000)
story.face(user, "left")
thought("........")
thoughtBalloon("balloonMsg0/14", 130)
thought("(I think I hear something...)")
thoughtBalloon("balloonMsg0/15", -130)
thought("(Where am I? Am I still alive...?)")
thoughtBalloon("balloonMsg0/16", 130)
thought("(Ugh... My energy... Something is stealing my energy!)")
thoughtBalloon("balloonMsg0/17", -130)
thought("(I must escape before they drain all my power!)")
breakWall(nil)
breakWall("breakEgg/0")
user:showDirectionEffect(story.effect("balloonMsg0/7"), 2000, 130, 100, { z = 10 })
breakWall("breakEgg/0")
breakWall("breakEgg/1")
breakWall("breakEgg/1")
user:showDirectionEffect(story.effect("balloonMsg1/1"), 2000, -130, 50, { z = 10 })
story.sound(user, "crackEgg")
user:delay(1000)
user:showDirectionEffect(story.effect("breakEgg/2"), 9000, 0, 0, { z = 5 })
user:showDirectionEffect(story.effect("balloonMsg1/2"), 2000, 130, 50, { z = 10 })
user:delay(1000)
story.sound(user, "crackEgg")
story.screen(user, "whiteOut")
story.moveOn(user, demon.field.extractionRoom2)
