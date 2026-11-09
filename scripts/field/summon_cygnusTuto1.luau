--!strict
-- Drill Hall (130030103), Kizan's battle lessons 20829 and 20831 in a copy of the user's own
local tutorial = require("lib/cygnus_tutorial")

tutorial.enterSolo(user, field.id, tutorial.event.drillHall)
if tutorial.isStarted(user, tutorial.quest.battleBasics1) or tutorial.isStarted(user, tutorial.quest.battleBasics2) then
	tutorial.fillLesson(field, tutorial.lesson.tino)
end
