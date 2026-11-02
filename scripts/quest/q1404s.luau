--!strict
-- Thieves of Kerning City (1404), start script, the Dark Lord (1052001). Starts
-- when QR 1406 is 4 (the job chosen on Maple Island). Accepting takes the user
-- to the Thieves' Hideout, any other choice rewrites QR 1406
local advancement = require("lib/job_advancement")

npc:sayNext(`So you are #b{user.name}#k. Mai told me a Beginner wished to walk in the shadows. I am the Dark Lord, the Thief Job Instructor.`)
npc:sayNextPrev("Thieves strike fast and vanish faster. We throw stars with claws or cut with daggers, and our luck decides more fights than our strength.")
advancement.startFirstJob(npc, user, quest, {
	offer = "If you truly wish to become a Thief, I will bring you to the #bThieves' Hideout in Kerning City#k. #rIf another path calls to you, I will point you to it.#k Now, will you become a Thief?",
	otherPaths = "Another path, then. That is your choice to make. Which one will it be?",
	farewell = function(path)
		return `You seek the strength of a {path.name}? Then go to #b{path.instructor}#k.`
	end,
})
