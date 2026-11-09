--!strict
-- Lesson 5 - Skills (20837) start, Kizan (1102102) in the Drill Hall (130030105): 5 Tinos only Elemental Slash can hurt
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("Try attacking a monster using your skills! Drag them to a hotkey to make them more convenient!")
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.teachCreationSkills(user)
tutorial.fillLesson(user.field, tutorial.lesson.elementalSlashTino)
tutorial.showLesson(user, tutorial.lessonHint.skillAttack)
npc:sayOk("Now use #rElemental Slash#k to defeat #b5 #o9300731##k monsters! The trick is, you can only take them out with an #rElemental Slash#k.")
