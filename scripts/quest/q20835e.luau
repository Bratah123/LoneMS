--!strict
-- The Chief Knights (20835) end, Hawkeye (1102112) in the Tranquil Garden (130030104): the five Chief Knights
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local me = tutorial.me
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.hawkeye, "Don't listen to ol' Neinheart, #h0#. Ye may as well introduce yerself to the other Chief Knights while yer here."),
	me("Oh, um, sure. My name's #h0#. I'm here to become a knight, defeat the Black Mage, save Maple World, and, just recently, be a spokesperson for bird-kind."),
	by(id.eckhart, "Big aspirations for such meager amounts of skill. May the shadows keep you safe until you learn some humility."),
	by(id.oz, "Oh, give the kid a break! Welcome to Ereve! We'll meet again more formally soon."),
	by(id.irena, "Not if the kid doesn't finish training first... Becoming a knight takes a lot of hard work and dedication."),
	by(id.mihile, "I hate to break up the party, but we have a meeting to get to. Sorry, kid. I'm sure we'll get a chance to talk more later."),
})
if not quest:complete() then
	return
end
tutorial.close(npc, by(id.hawkeye, "Yer right, Mihile. We've got to get goin', #h0#. Keep up with yer trainin'."))
