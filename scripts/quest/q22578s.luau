--!strict
-- Question about the Secret Organization (22578), start script, Mir (1013000): ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Master, we delivered the #t4032471#. What do you think the Secret Organization is really doing?",
	{ me = "Getting rid of the Zombies in the Forest of the Dead, I guess. That helps the people of #m211000000#." },
	"Then they must be the good guys! I just wish they weren't so secretive about everything.",
}, "Let's keep doing their missions, master. Helping people is what a Dragon Master does!")
