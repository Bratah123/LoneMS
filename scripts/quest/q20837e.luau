--!strict
-- Lesson 5 - Skills (20837) end, Kizan (1102102): off to Kia's Test Site (130030106), a copy of the user's own
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("So you used Elemental Slash to take down those monsters? Not bad... Not bad at all. That's how I do it.")
npc:sayNext("I think you're about ready to be a Knight-in-Training. I'll send you to the Test Site. Keep your head up. That's what I'd do.")
if not quest:complete() then
	return
end
user:createInstance(tutorial.event.testSite, tutorial.field.testSite)
