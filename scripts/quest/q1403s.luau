--!strict
-- Bowmen of Henesys (1403), start script, Athena Pierce (1012100). Starts
-- when QR 1406 is 3 (the job chosen on Maple Island). Accepting takes the user
-- to the Bowman Instructional School, any other choice rewrites QR 1406
local advancement = require("lib/job_advancement")

npc:sayNext(`Hello, #b{user.name}#k. I've heard plenty about you from Mai. You are interested in becoming a Bowman, right? My name is Athena Pierce, Bowman Job Instructor. Nice to meet you!`)
npc:sayNextPrev("How much do you know about Bowmen? We use bows or crossbows to attack enemies at long range, mainly. We're a bit slower than others, but our arrows never miss their mark!")
advancement.startFirstJob(npc, user, quest, {
	offer = "If you really wish to become a Bowman, I will bring you to the #bBowman Instructional School in Henesys#k using my power as the Job Instructor. #rIf you are interested in other jobs, however, I will help you find your true path.#k Now, would you like to become a Bowman?",
	otherPaths = "So, you have chosen another path. That is your decision, of course. Which path will you now choose?",
	farewell = function(path)
		return `You seek the powerful strength of a {path.name}, do you? Then I'll send you to #b{path.instructor}#k.`
	end,
})
