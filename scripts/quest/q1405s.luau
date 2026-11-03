--!strict
-- Pirates of the Nautilus (1405), start script, Kyrin (1090000)
local advancement = require("lib/job_advancement")

npc:sayNext(`So you're #b{user.name}#k. Mai sent word that a Beginner wants to sail with the Pirates. I'm Kyrin, captain of the Nautilus and the Pirate Job Instructor.`)
npc:sayNextPrev("Pirates fight their own way. Some of us use our fists and Knucklers up close, others fire Guns from afar. Either way, we fight with flair and our dexterity decides the battle.")
advancement.startFirstJob(npc, user, quest, {
	offer = "If you truly wish to become a Pirate, I'll bring you aboard the #bNautilus#k right away. #rIf another path calls to you, I'll point you to it.#k So, will you become a Pirate?",
	otherPaths = "Not the sea for you, then? That's your call to make. Which path will you take instead?",
	farewell = function(path)
		return `You want the strength of a {path.name}? Then off you go to #b{path.instructor}#k.`
	end,
})
