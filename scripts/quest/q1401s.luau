--!strict
-- Warriors of Perion (1401), start script, Dances with Balrog (1022000). Starts
-- when QR 1406 is 1 (the job chosen on Maple Island). Accepting takes the user
-- to the Warriors' Sanctuary, any other choice rewrites QR 1406
local advancement = require("lib/job_advancement")

npc:sayNext("So, you are the person Mai recommended. You seek to become a Warrior, am I right? I am Dances with Balrog, the Warrior Job Instructor. I instruct newcomers in the ways of battle.")
npc:sayNextPrev("How much do you know about Warriors? Warriors have great strength and high HP, and face their enemies up-close with powerful attacks. Sounds fun, right?")
advancement.startFirstJob(npc, user, quest, {
	offer = "You look like you are more than qualified. If you wish to become a Warrior, I welcome you. If you accept, I will use my power as the Job Instructor to bring you to the #bWarriors' Sanctuary in Perion#k right away. #rThere are still paths for you even if you change your mind.#k",
	otherPaths = "You do not wish to choose the path of a Warrior? Very well. There are four other paths you can choose.",
	farewell = function(path)
		return `Do you want to go the way of the {path.name}? I'll admit I'm disappointed, but I'll respect your decision and send you to #b{path.instructor}#k.`
	end,
})
