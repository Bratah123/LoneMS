--!strict
-- Is Dragon Mounting Possible? (22401), start script, Mir (1013000)
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Master, what is it? Huh? Mounting? Isn't that like riding around on pigs or birds or wolves? What about it?",
	{ me = "Well, I was wondering if you think it's possible for me to ride an Onyx Dragon." },
	"Ride an Onyx Dragon... HOLD ON JUST A MINUTE. What are you saying? You want to...ride me? But I'm your partner, not some little pet! How could you, master...",
	{ me = "Don't be silly! That's why I want to know if I can ride you. BECAUSE you're my partner..." },
	"Oooh, I get... Wait, huh?! Well, I suppose it would make things more convenient, but if I ever get tired, I get to ride on you, okay?",
	{ me = "What?! Are you trying to kill your one and only master?" },
	"Fine, fine. Nevermind. I was just joking anyways. If I tried to ride on your back, you'd turn into a flat old pancake. But if you want to ride me, no problem. You're not that big.",
	{ me = "So it's okay for me to ride on your back then?" },
	"Yea, why not? I can fly a whole lot faster than you anyway. But we can't just take off here and now. Two things must be prepared first.",
}, "You need a saddle and the Monster Rider skill! I don't think you'd survive long on my back without something to sit on. Go tell #b#p1032001##k it's possible!")
