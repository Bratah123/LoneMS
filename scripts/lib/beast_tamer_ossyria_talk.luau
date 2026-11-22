--!strict
-- The Beast Tamer's Ariant and Magatia dialog (59190-59237) and its scene lines
local questTalk = require("lib/quest_talk")

local talk = {}

export type Line = questTalk.Page

export type Side = questTalk.Side

export type Talk = {
	start: Side?,
	finish: Side?,
	waiting: string?,
	pending: string?,
}

export type SceneLine = { text: string, speaker: number?, player: boolean? }

local steps: { [number]: Talk } = {
	[59190] = {
		start = {
			pages = {
				"So the mysterious magician was #rCommander Arkarium#k himself. You are lucky Phantom pulled you out of that arena in one piece.",
				"He did not leave empty-handed. Several of the Tournament's participants vanished with him, and the Empress will not let that stand.",
				"Your old friends from Triple Volt came by this morning, demanding to help. I did not have the heart to send them away. Will you look into the kidnappings?",
			},
			no = "Every hour we wait, the trail grows colder.",
		},
		finish = {
			pages = { "I'll take that Tournament ticket back, it has served its purpose. Go and speak with #b#p9390363##k and #b#p9390362##k in #b#m130000101##k." },
		},
	},
	[59191] = {
		start = {
			pages = {
				"Hey, it's the animal whisperer! Relax, Triple Volt is on the side of good now. Mostly.",
				"Word is, folks in #b#m260000000##k saw four people bound in metal chains, dragged off by some creep in a cloak. Sounds like our kidnapper, right?",
				"Victor and I are heading to the desert right now. Meet us in #b#m260000000##k?",
			},
			yes = { "See you in the desert. Bring something to drink, it gets hot." },
		},
		waiting = "We'll be waiting in #b#m260000000##k. Don't get lost!",
		finish = {
			pages = { "You made it! Victor found an informant who knows something about the chained captives. Talk to him. Just... keep your wallet close." },
		},
	},
	[59192] = {
		start = {
			pages = {
				"My informant won't say a word for free. First he wants #b100 #t4000324##k.",
				"The #r#o2100100##k around the desert carry them. Can you get them?",
			},
		},
		waiting = "The informant still wants #b100 #t4000324##k from the #r#o2100100##k.",
		finish = {
			pages = { "Clovers, a hundred of them. He's happy... for now. He already has another demand, of course." },
		},
	},
	[59193] = {
		start = {
			pages = { "Now he wants #b10 #t2022155##k. They aren't easy to find. Hunt the monsters near the desert and bring them back." },
		},
		waiting = "Ten #b#t2022155##k. The desert monsters have them.",
		finish = {
			pages = { "Ten bottles of mist. One more demand, he says, and then he talks." },
		},
	},
	[59194] = {
		start = {
			pages = { "The last one, I swear: #b100 #t4000327##k from the #r#o2100107##k. Then he spills everything." },
		},
		waiting = "One hundred #b#t4000327##k from the #r#o2100107##k. Almost there.",
		finish = {
			pages = { "That's everything he asked for. He's writing something down for us now." },
		},
	},
	[59195] = {
		start = {
			pages = {
				"The informant passed along a note. Here, read it yourself.",
				"#b'Find the fifth O from the east side of the town.'#k\r\nWhat a creep, after all that hard work! Will you investigate #b#m260000200##k?",
			},
		},
		waiting = "Count the round houses of #b#m260000200##k from the east. The fifth one!",
	},
	[59196] = {
		start = {
			pages = {
				"You... I know you. You fought in the Tournament of Heroes. So did I, before a man in a cloak sold me to #r#p9390364##k.",
				"The others he took were not sold here. He headed for Magatia with them. But Bobo still keeps a dozen of us in chains in his back room.",
				"Please, stop #r#p9390364##k and set us free!",
			},
			yes = { "Talk to him. He will not let us go without a fight." },
		},
		waiting = "Bobo is right there. Make him free us!",
		pending = "Bobo still holds the others in his back room. Please, free them!",
		finish = {
			pages = {
				"You did it! Every one of us is free. I'll never forget this.",
				"Before he ran, Bobo bragged that the cloaked man was heading to #b#m261000000##k to sell his 'leftovers' to the scientists there. It must be Arkarium.",
			},
			yes = { "Go to Magatia. An #b#p9390368##k there has been asking around for a Beast Tamer." },
		},
	},
	[59221] = {
		start = {
			pages = {
				"Shhhh! Lower your voice, before we get caught! You're the Beast Tamer Victor told me about?",
				"The people you're looking for are being used in experiments. To get into the labs I need the Zenumists and the Alcadnos on my side.",
				"That means bribes. Will you help me?",
			},
		},
		finish = {
			pages = { "Good. The leaders of both societies have expensive tastes. Talk to me when you're ready to go shopping." },
		},
	},
	[59222] = {
		start = {
			pages = {
				"#b#p2111000##k, the Zenumist leader, adores dishes made from #b#t4034051##k.",
				"Collect #b5#k of them from the #r#o7150003##k in Edelstein's #bVerne Mine#k. Can you do that?",
			},
		},
		waiting = "Five #b#t4034051##k, from the #r#o7150003##k in Verne Mine.",
		finish = {
			pages = { "Ugh, it smells awful. He'll love it." },
		},
	},
	[59223] = {
		start = {
			pages = { "#b#p2111001##k of the Alcadnos needs #b#t4034053##k for his research. Hunt the #r#o7150004##k in Verne Mine and bring me #b5#k shards." },
		},
		waiting = "Five #b#t4034053##k, from the #r#o7150004##k in Verne Mine.",
		finish = {
			pages = { "Light as a feather. Perfect." },
		},
	},
	[59224] = {
		start = {
			pages = { "I had a cook turn the livers into a proper dish. Deliver this #b#t4034052##k to #b#p2111000##k at the Zenumist Society, will you?" },
		},
		waiting = "Give the #b#t4034052##k to #b#p2111000##k at the Zenumist Society.",
		finish = {
			pages = { "A gift from the Omega Sector? Racaroni liver, prepared properly... You understand tradition. Very well, the Zenumists will help you find #r#o8860000#'s#k men." },
		},
	},
	[59225] = {
		start = {
			pages = { "The Zenumists are with us. Now take this #b#t4034054##k to #b#p2111001##k at the Alcadno Society." },
		},
		waiting = "Give the #b#t4034054##k to #b#p2111001##k at the Alcadno Society.",
		finish = {
			pages = { "An ultralight alloy! Now this is the future of alchemy. Fine, the Alcadnos will help you track down #r#o8860000#'s#k men." },
		},
	},
	[59226] = {
		start = {
			pages = {
				"Both societies will look the other way. Now we search their labs.",
				"Victor and Vincent take the Alcadno Laboratory. You and I take the #bZenumist Laboratory#k. Meet me there.",
			},
		},
		waiting = "Meet me in the #bZenumist Laboratory#k.",
		finish = {
			pages = { "You made it. I've been studying the blueprint of this place. Something doesn't add up." },
		},
	},
	[59227] = {
		start = {
			pages = { "There are six research rooms in the Zenumist Laboratory. Search all of them and tell my partner in #b#m261010001##k if you find anything suspicious." },
		},
		waiting = "Search the research rooms. My partner waits in #b#m261010001##k.",
		finish = {
			pages = { "You noticed it too? There's a ladder behind the crates in this room. It leads to a floor that isn't on any blueprint." },
		},
	},
	[59228] = {
		start = {
			pages = { "I'll keep watch here. Climb the hidden ladder in #b#m261010001##k and see what's up there." },
		},
		waiting = "The hidden ladder is here in #b#m261010001##k. Go up!",
		finish = {
			pages = {
				"Don't just stand there! They took the others one by one, and none of them ever came back!",
				{ me = "Vicky, breathe. I'm getting you out of here." },
			},
			yes = { "...Okay. Okay. I'm calm. Sort of." },
		},
	},
	[59229] = {
		start = {
			pages = { "The cell opens with a Card Key. The #r#o3110300##k around the lab carry them. Bring me one... and make sure it's the right one!" },
		},
		waiting = "Get a Card Key from the #r#o3110300##k!",
		finish = {
			pages = { "An #b#t4034031##k. Let me try... No! It doesn't fit!" },
		},
	},
	[59230] = {
		start = {
			pages = { "Who makes more than one kind of card key?! Try the #r#o3110302##k this time." },
		},
		waiting = "The #r#o3110302##k must have another one.",
		finish = {
			pages = { "A #b#t4034032##k! ...Wrong again!" },
		},
	},
	[59231] = {
		start = {
			pages = { "Third time's the charm. The #r#o3110303##k have to be carrying the right key." },
		},
		waiting = "The #r#o3110303##k have the last key. Please hurry!",
		finish = {
			pages = {
				"The #b#t4034033##k... It worked! I'm free!",
				"The others were taken somewhere else through a secret path. The agent says the blueprint shows where it starts.",
			},
		},
	},
	[59232] = {
		start = {
			pages = {
				"The blueprint shows a #bhidden switch between two iron plates#k in #b#m261010003##k. It opens a secret path.",
				"Whatever is down there, it isn't on any record. Will you go and find the missing prisoners?",
			},
			yes = { "Be careful. If the rumors are right, what's down there isn't human anymore." },
		},
		waiting = "The switch is between the two iron plates in #b#m261010003##k.",
		pending = "That... thing. It used to be one of us. Please, end its suffering.",
		finish = {
			pages = {
				"What is this place? You... you beat that thing? It was one of us. They turn people into monsters down here.",
				"I heard the scientists laughing about more 'subjects' in the next room.",
			},
		},
	},
	[59233] = {
		start = {
			pages = { "Go through to #b#m866604000##k. Defeat #r8 #o9390922##k and #r30 #o3110303##k, and free them from this nightmare. Please!" },
			yes = { "When it's over, tell the Omega Sector agent what happened here." },
		},
		waiting = "The others are in #b#m866604000##k, through the passage.",
		pending = "Croak says the other victims are in #b#m866604000##k. Free them, then report to me.",
		finish = {
			pages = { "You saved them all? Then the experiments in this lab are finished. You have my thanks, Beast Tamer." },
		},
	},
	[59234] = {
		start = {
			pages = {
				"Victor and Vincent went ahead to the Alcadno Laboratory, and they haven't come back. I'm worried.",
				"Will you make sure they're okay? And tell them I'll be waiting for them in #b#m261000000##k.",
			},
		},
		waiting = "Find #b#p9390462##k in the Alcadno Laboratory.",
		finish = {
			pages = {
				"Vicky's safe? Phew. ...She's waiting for me? Of course she is.",
				"We found a bunch of mechanical monsters down here, but the lab is locked. We need a key.",
			},
		},
	},
	[59235] = {
		start = {
			pages = { "We split up and look for the key. Defeat the #r#o4110302##k. One of them has to be carrying a Card Key." },
		},
		waiting = "The #r#o4110302##k have the Card Key.",
		finish = {
			pages = { "The #b#t4034034##k. Now we can open the secret path." },
		},
	},
	[59236] = {
		start = {
			pages = {
				"The victims are down a secret path that radiates bright light, right behind me.",
				"Defeat #r2 #o9390923##k and #r20 #o5110300##k. Can you do it?",
			},
			yes = { "Press up at the glowing wall when you're ready." },
		},
		waiting = "The secret path is the glowing wall behind me.",
		finish = {
			pages = {
				"Woo-hoo! Everyone is safe. The #bOmega Sector#k will lead them to #b#m130000000##k.",
				"Head to #b#m130000000##k and speak to #b#p1101002##k.",
			},
		},
	},
	[59237] = {
		finish = {
			pages = {
				"Our beautiful #rAlchem V#k! Scrap metal! You'll pay for this, Beast Tamer!",
				"Triple Volt, retreat! RETREAT!",
			},
		},
	},
}

talk.steps = steps

talk.idle = {
	[9390362] = "You see the way Vicky looks at me? Totally in love.",
	[9390363] = "We are Triple Volt, and you're about to get SHOCKED!",
	[9390366] = "I... no longer have any hope...",
	[9390379] = "Thanks to you, I can walk the streets of Ariant again.",
	[9390368] = "Shhhh! Lower your voice, before we get caught!",
	[9390458] = "Shhhh! Lower your voice, before we get caught!",
	[9390459] = "Shhhh! Lower your voice, before we get caught!",
	[9390460] = "Shhhh! Lower your voice, before we get caught!",
	[9390369] = "Why are you just standing there?!",
	[9390370] = "I'll be waiting for Vincent in Magatia.",
	[9390371] = "What is this place?",
	[9390462] = "You see the way Vicky looks at me? Totally in love.",
	[9390377] = "Triple Volt never gives up!",
	[9390364] = "Be happy that I even feed you!",
	[2111000] = "True Alchemy is associated with magical power.",
	[2111001] = "It is foolish to judge them by their looks.",
}

talk.noteHint = "Here's the note. The houses of #b#m260000200##k are round, like O's. Count them from the east. The fifth one is where we look."

talk.bobo = {
	note = {
		"Who let you in here? This is a private establishment!",
		"...A note? 'The fifth O from the east.' Bah! My slaves are mine, fair and square. Get out before I put you in chains too!",
	},
	afterNote = "(Bobo has none of the Tournament's fighters... but one of his slaves keeps staring at you. Talk to #b#p9390366##k.)",
	fight = "Free them? Over my dead body! Come on, then, let's settle this in the back!",
	beaten = "Fine, fine! Take them! Go bother #b#p9390379##k in #b#m260000200##k and leave me alone!",
}

talk.alcadno = {
	lockedOut = "Triple Volt's robot is still out there. Head back through the glowing wall and finish it, or we'll never get the captives home.",
	goBack = "Go back through the secret path now?",
	sealed = "The glowing wall is quiet now. Report to the #b#p9390460##k.",
	notYet = "A bright light leaks from the wall, but it won't open.",
	alchemFight = "Hand over those guardian animals, and nobody gets zapped! ...Fine. Alchem V, ATTACK!",
	leave = "Go back to #b#m261020000##k?",
	menu = "What do you want, Beast Tamer?",
}

talk.lab = {
	enterRoom = "The passage beyond is sealed. Talk to #b#p9390371##k first.",
	notOpen = "The iron plates don't budge.",
	cellLocked = "The ladder leads to a locked hatch.",
	labCleared = "The victim's suffering is over. Talk to #b#p9390371##k.",
	roomCleared = "Every victim in this room is at peace. Report to the Omega Sector agent.",
	bossCleared = "The secret path is clear.",
}

local scene: { [string]: { SceneLine } } = {
	freedCaptives = {
		{ speaker = 9390366, text = "The chains are off! Everyone, out, before Bobo's guards come back!" },
		{ player = true, text = "(The captives pour out into the streets of Ariant, blinking in the sunlight.)" },
		{ speaker = 9390366, text = "Meet me in town. There is something you need to hear." },
	},
	vickyCell = {
		{ speaker = 9390369, text = "Is someone there? Help! Over here!" },
		{ player = true, text = "Vicky?! What are you doing in a cage?" },
		{ speaker = 9390369, text = "Long story. Short version: Arkarium's scientists. Now get me OUT!" },
	},
	alcadnoWay = {
		{ player = true, text = "(The passage from the Zenumist side opens onto the Alcadno Laboratory. Victor and Vincent should be close.)" },
		{ speaker = 9390370, text = "Tell Vincent I'm waiting! And tell him to be careful!" },
	},
	ambush = {
		{ player = true, text = "(As you leave the Alcadno Lab, the ground shakes. Something huge is coming.)" },
		{ speaker = 9390377, text = "Triple Volt is back, and better than ever! Behold, the mighty Alchem V!" },
		{ player = true, text = "Seriously? Again?" },
		{ speaker = 9390377, text = "Hand over those guardian animals! Alchem V, get them!" },
	},
	magatiaHome = {
		{ speaker = 9390388, text = "The captives from Magatia have arrived in Ereve. You brought them home." },
		{ player = true, text = "(They walk past without a word, staring at nothing.)" },
		{ speaker = 9390388, text = "Something is wrong with them. Come and see me when you're ready." },
	},
}

talk.scene = scene

return talk
