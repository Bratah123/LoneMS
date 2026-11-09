--!strict
-- Certified Knight (20838) start, Kia (1102104) in the Test Site (130030106): break the boxes, bring 3 Proofs of Exam
local tutorial = require("lib/cygnus_tutorial")

npc:sayNext("#b*tap, tap, whirrrr, bang, bang*#k")
npc:sayNext("EEEEEEEK! Don't sneak up on me like that! I almost sliced my tail off! Anyway, I'm #p1102104#! You ready to begin the test?")
npc:sayNext("It's easy, easy, easy! See those boxes? Break them! Then defeat the monsters that pop out! You'll get some #t4033670# items if you do! Whee!")
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.showLesson(user, tutorial.lessonHint.boxes)
npc:sayOk("Just use #bregular attacks to break the boxes#k! Then use #bskills to defeat the monsters#k! I need 3 #t4033670# items!")
