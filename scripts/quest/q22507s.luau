--!strict
-- What is a Dragon Master? (22507), start script, Mir (1013000): no end NPC, so it ends here
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Wow, that milk was so good! I feel so strong now!",
	{ me = "#p1013000#, you got bigger... And I feel stronger, too. How is that possible?" },
	"That's the pact, master! Once a Dragon and a Human are connected through a pact, when one grows stronger, the other grows stronger too.",
	"That's what it means to be a #bDragon Master#k. You and I will grow together!",
	{ me = "Grow together...? But it's not like we have anyone to fight." },
}, "Then let's find someone who needs our help! Use my strength whenever you want, master!")
