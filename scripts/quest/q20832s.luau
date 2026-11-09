--!strict
-- Lesson, Interrupted (20832) start, Kizan (1102102): Kiku calls the instructors away, and the lesson ends
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.kizan, "Your basic attacks no longer make me want to cry. It is time to teach you something more advanced!"),
	by(id.kiku, "Hey, everyone. You having fun with your training, #h0#? Kimu, Kizan, can I speak to you for a moment?"),
	by(id.kizan, "#h0#! Take a break! That's an order!"),
	by(id.kiku, "(Kiku whispers to the others.)"),
	by(id.kizan, "!!!"),
	by(id.kimu, "..."),
})
if not tutorial.pass(quest) then
	return
end
tutorial.close(npc, by(id.kizan, "#h0#! Do not move from that spot! I will return shortly."))
