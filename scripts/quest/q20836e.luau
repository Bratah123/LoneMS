--!strict
-- Lesson, Resumed (20836) end, Kizan (1102102) in the Drill Hall (130030105): the skill window
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("You haven't forgotten my last lesson, have you?! Press #rCtrl#k to perform a regular attack!\r\nTime for the next lesson! Ready?!")
if not quest:complete() then
	return
end
tutorial.showLesson(user, tutorial.lessonHint.skillWindow)
npc:sayOk("Skill attacks! They dish out the pain! Open your Skill window by pressing the #bK key#k to access your skills.\r\nYou'll get more skills once you're more experienced, so never stop training!")
