--!strict
-- Lesson, Resumed (20836) start, Kizan (1102102) in the Tranquil Garden (130030104): back to the Drill Hall (130030105)
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("THERE YOU ARE! I told you not to move! You're going to pay for that. Maybe not today, maybe not tomorrow, but one day, when you're on a particularly annoying mission, know that I've secretly arranged it. Now get back to the Drill Hall!")
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
user:warp(tutorial.field.drillHall2, 0)
