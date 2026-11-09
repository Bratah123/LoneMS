--!strict
-- Lesson 1 - Ereve History (20826) start, Kinu (1102103): the history lesson, until Hawkeye barges in
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.kinu, "Your first lesson will be about Ereve. Ereve is a floating island, held aloft by the Empress's powers. It has remained stationary for a number of years, but it once floated about Maple World like a ship."),
	by(id.kinu, "Right now, we're focused on gathering information on the Black Mage and preparing our forces to face him. It's some serious business, let me tell you."),
	by(id.kinu, "The knights themselves are gathered into 5 groups, based around the Spirits of Light, Fire, Wind, Lightning, and Darkness. Each group is led by a Chief Knight and... Oh, here is one now. Hello, Hawkeye."),
	by(id.hawkeye, "Ahoy! I wanted to welcome the new knight in person. I must give ye my apologies, for I left the muffins I baked ye on my ship."),
	by(id.kinu, "Hawkeye, this is highly unorthodox!"),
	by(id.hawkeye, "Yar, have a heart, Kinu. Don't ye remember yer first day with the knights? Wasn't it a mite overwhelming without a friend?"),
})
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.close(npc, by(id.kinu, "I suppose I could bend the rules this once. #h0#, meet Hawkeye, the Chief Knight of Lightning."))
