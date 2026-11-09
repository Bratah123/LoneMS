--!strict
-- Drill Hall (130030105), Kizan's skill lesson 20837 in a copy of the user's own
local tutorial = require("lib/cygnus_tutorial")

tutorial.enterSolo(user, field.id, tutorial.event.drillHall2)
if tutorial.isStarted(user, tutorial.quest.skills) then
	tutorial.fillLesson(field, tutorial.lesson.elementalSlashTino)
end
