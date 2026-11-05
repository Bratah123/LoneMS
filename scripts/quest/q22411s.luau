--!strict
-- Uncomfortable Saddle II (22411), start script, Mir (1013000), auto start at level 120
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Master... I hate to say it, but it's happening again.",
	{ me = "Don't tell me... the saddle?" },
	"It's way too small! I can barely spread my wings, let alone fly with you on my back.",
	{ me = "Another saddle... This is going to be expensive." },
}, "Sorry, master! Let's go see #b#p2060005##k in the #b#m230000000##k and ask him for a bigger one.")
