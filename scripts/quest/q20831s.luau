--!strict
-- Lesson 3 - Battle Basics 2 (20831) start, Kizan (1102102) in the Drill Hall (130030103): Tinos and their feathers
local tutorial = require("lib/cygnus_tutorial")

if not npc:askAccept("Did you enjoy the drink? You better have! It is the special concoction of my people, the Piyo Tribe!\r\nNow... Pop quiz! Do you remember how to fight? Defeat 3 #o9300730# monsters and bring me 3 #t4000489# items!") then
	npc:sayOk("What? Your failure is my failure as a teacher, and I never fail!")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.fillLesson(user.field, tutorial.lesson.tino)
tutorial.showLesson(user, tutorial.lessonHint.attack)
npc:sayOk("What do you mean, you don't know what to do? Press the #rCtrl key#k to perform a basic attack! What do you mean, I forgot to tell you how to pick up items? Just press the #rZ key#k!")
