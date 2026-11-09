--!strict
-- Lesson 3 - Battle Basics 1 (20829) start, Kizan (1102102) in the Drill Hall (130030103): 3 Training Tinos
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("Yo! I'm Kizan. I'm gonna teach you to get rough-and-tumble.")
if not npc:askAccept("Chin up! No slouching! I'm going to whip you into shape! You ready?") then
	npc:sayOk("What, are you too good to fight?!")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.fillLesson(user.field, tutorial.lesson.tino)
tutorial.showLesson(user, tutorial.lessonHint.attack)
npc:sayOk("First off, you need to know how to attack. The most basic swing is with the #rCtrl key#k. Go defeat #b3 #o9300730##k monsters in the Drill Hall and show me that you can handle it.")
