--!strict
-- Tiny Bird (20833) start, Tiny Bird (1102113) in the Drill Hall (130030103): follow it to the Tranquil Garden (130030104)
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local me = tutorial.me
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.tinyBird, "(*chirp, chirp*)"),
	me("Look! It's a bird! Is it talking to me?"),
	by(id.tinyBird, "*chirp, chirp, chirp*"),
	me("OMIGOODNESS! I can understand birds! I must be some sort of superhero. It... wants me to follow it. I'm sure Kizan won't mind."),
})
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
user:warp(tutorial.field.tranquilGarden, 0)
