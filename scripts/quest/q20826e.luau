--!strict
-- Lesson 1 - Ereve History (20826) end, Hawkeye (1102112): his welcome, then Kinu finishes the lesson
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local me = tutorial.me
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.hawkeye, "'Tis a pleasure to welcome ye to the knights."),
	me("How kind! Thank you!"),
	by(id.hawkeye, "Anything ye need, ye come straight to me, ol' Hawkeye, captain of the Thunder Breakers. I beg yer pardon, but what was yer name again? I plumb forgot already."),
	by(id.kinu, "Hawkeye, the new recruit's name is #h0#! Now, shoo!"),
	by(id.hawkeye, "I promise, I won't forget yer name the next time we meet."),
	by(id.kinu, "Wonderful. Now, off you go, Hawkeye!"),
	by(id.kinu, "Finally! Where was I? Oh yes, once your initial training is over, you will choose your knightly path and be promoted to Knight-in-Training! The paths you can pick from are Light, Fire, Wind, Lightning, and Darkness."),
	by(id.kinu, "As a Cygnus Knight, your duty will be to protect the Empress, defeat the Black Mage, spy on his henchmen, and keep peace in Maple World. Simple, yes?"),
})
if not quest:complete() then
	return
end
tutorial.close(npc, by(id.kinu, "I've given you enough to ponder. Go speak with Kimu for your next lesson."))
