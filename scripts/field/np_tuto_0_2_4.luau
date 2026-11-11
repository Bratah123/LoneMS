--!strict
-- Node 0 of Space Station Hectare 2 (552000022): Burke sees the Master Key, then Hectare 2
local tutorial = require("lib/jett_tutorial")

local burke = tutorial.npc.burke
user:forcedInput("none")
tutorial.talk(user, {
	tutorial.by(burke, "You found the #bMaster Key#k!"),
	tutorial.by(burke, "The ship's all prepped! Let's turn and burn!"),
	tutorial.me("(Never thought I'd be on this side of the law. Only thing I care about now is finding the dog that did this to me...)"),
})
tutorial.moveOn(user, tutorial.field.hectare2)
