--!strict
-- The Tranquil Garden (20834) start, Cygnus (1102106) in the Tranquil Garden (130030104): a girl who is no knight
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local me = tutorial.me
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.cygnus, "Hello, are you one of the new recruits?"),
	me("Yes, I'm #h0#. This is my first time in Ereve. It's pretty here."),
	by(id.cygnus, "Ereve is a beautiful place, and peaceful. Has your training been difficult?"),
	me("Nothing I can't handle. I'm here to fight for Maple World, and I know that won't be easy."),
	by(id.cygnus, "I-I wish that it wasn't so. The suffering of so many weighs heavily on me..."),
	me("Umm, I'm sorry, but who are you? You don't look like a Cygnus Knight."),
})
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.close(npc, by(id.cygnus, "I-I am..."))
