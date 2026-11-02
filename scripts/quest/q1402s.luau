--!strict
-- Magicians of Ellinia (1402), start script, Grendel the Really Old (1032001).
-- Starts when QR 1406 is 2 (the job chosen on Maple Island). Accepting takes the
-- user to the Magic Library, any other choice rewrites QR 1406
local advancement = require("lib/job_advancement")

npc:sayNext("Ah, so you are the one that Mai was talking about. How do you do? I heard that you are interested in the path of a Magician. If that's the case, I will help guide you. I am Grendel the Really Old, the Magician Job Instructor.")
npc:sayNextPrev("I'm sure you already know a little bit about Magicians. With high intelligence as our foundation, we learn all manner of magic spells to wield in battle. Range is not a concern for us, but our low HP is our weakness. We've come up with many ways around that, though, so don't worry too much.")
advancement.startFirstJob(npc, user, quest, {
	offer = "I see that you are more than qualified to become a Magician... would you like to become a Magician? If you accept, I will use my power as the Job Instructor to bring you to the #bMagic Library in Ellinia#k. I'll perform the Job Advancement once we meet in person. #rThere are still other paths open to you if you change your mind, and I will help you find them if you do.#k",
	otherPaths = "You are not content with the path of a Magician? That is unfortunate, but I will respect your decision. Which path will you now choose?",
	farewell = function(path)
		return `You're choosing {path.name}? That's disappointing. But if you're sure, I'll send you to #b{path.instructor}#k.`
	end,
})
