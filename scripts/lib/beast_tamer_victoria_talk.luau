--!strict
-- The Beast Tamer's Ereve, Sleepywood and El Nath arc 59100-59142: the dialog
local direction = require("lib/direction")

local talk = {}

talk.npc = {
	neinheart = 1101002,
	mihile = 1101003,
	oz = 1101004,
	irena = 1101005,
	eckhart = 1101006,
	hawkeye = 1101007,
	evan = 9390391,
	dug = 9390352,
	canary = 9390353,
	minah = 9390354,
	leon = 9390355,
	leonFound = 9390360,
	mudry = 9390361,
	tristanTreasure = 9390425,
	vicky = 9390346,
	vincent = 9390347,
	victor = 9390348,
	arby = 9390381,
	fort = 9390382,
	lai = 9390383,
	eka = 9390384,
}

local npcs = talk.npc

export type Line = string | direction.Line

export type Offer = {
	pages: { Line },
	accept: string,
	yes: { Line }?,
	no: string?,
}

export type Finish = {
	pages: { Line },
	after: { Line }?,
}

export type Talk = {
	start: Offer?,
	finish: Finish?,
	waiting: string?,
}

local function me(text: string): direction.Line
	return { text = text, player = true }
end

local function as(speaker: number, text: string): direction.Line
	return { text = text, speaker = speaker }
end

local quests: { [number]: Talk } = {
	[59100] = {
		start = {
			pages = {
				"So you are the one the Arboren creatures follow. Evan vouches for you, but Evan vouches for anyone who can stand up straight.",
			},
			accept = "I don't trust heroes I haven't tested. Chief Knight #bMihile#k will meet you on the way to the Knights Chamber. Will you go?",
			no = "Then you are not ready. Come back when you are.",
		},
		finish = {
			pages = {
				"Neinheart's first test is in #bSleepywood#k. They say the hero #bTristan#k left his sword buried somewhere under that town.",
				"Find #bDug the Excavator#k. If anyone knows where the sword lies, it is him.",
			},
			after = { "Good luck. The Knights will be watching." },
		},
	},
	[59125] = {
		start = {
			pages = { "Tristan's Sword? Everybody wants Tristan's Sword! You know what I want? My #bexcavation tools#k back!" },
			accept = "The monsters around #bAnother Door#k swiped my #b#t4034017##k. Bring me 50 and maybe I'll talk.",
			yes = { "Try the Wild Kargos at the #b#m105030100##k and the Dark Drakes at the #b#m105020400##k." },
			no = "No tools, no talk.",
		},
		finish = { pages = { "My tools! All 50 of them! You're alright, kid." } },
		waiting = "I still need my #b#t4034017##k. Fifty of them.",
	},
	[59126] = {
		start = {
			pages = { "Truth is, I don't know where the sword is. But #bCanary#k might. Last I heard, he was digging in the #b#m105020000##k." },
			accept = "Go find him for me?",
		},
		finish = {
			pages = {
				"Dug sent you? Ha! Then tell Dug I want MY equipment back too!",
				as(npcs.eka, "Does everyone in this cave lose their stuff?"),
			},
		},
		waiting = "Canary is in the #b#m105020000##k, in the Drake Cave.",
	},
	[59127] = {
		start = {
			pages = { "Tristan's Sword can wait. The #bDrakes#k in here stole my #b#t4034018##k!" },
			accept = "Get me 60 of them back and I'll tell you what I know.",
		},
		finish = { pages = { "That's every last one! Thanks, friend." } },
		waiting = "Sixty #b#t4034018##k. The Drakes have them.",
	},
	[59128] = {
		start = {
			pages = { "About that sword... I don't actually know much. But my friend #bMinah#k does. She's in the #b#m105020300##k." },
			accept = "Will you go see her?",
		},
		finish = {
			pages = {
				"Canary sent you? Before you ask anything: somebody stole my equipment too! What is wrong with this place?",
				me("Not again..."),
				as(npcs.lai, "Can we skip to the part where somebody tells us where the sword is?"),
			},
		},
		waiting = "Minah is in the #b#m105020300##k.",
	},
	[59129] = {
		start = {
			pages = { "Help me first. The Ice Drakes and Dark Drakes around here took my #b#t4034019##k." },
			accept = "Bring me 70 of them. Then we'll talk about Tristan.",
		},
		finish = { pages = { "You really got them all. Okay, okay. Tristan's Sword." } },
		waiting = "Seventy #b#t4034019##k, please. The Drakes in this cave have them.",
	},
	[59130] = {
		start = {
			pages = { "I think the sword is past a place they call #bAnother Door#k, deep in the Cursed Temple." },
			accept = "Dug is already there. Will you meet him at Another Door?",
		},
		finish = { pages = { "You made it. Do you feel it? There's a strange shadow over this place. Something guards the way in." } },
		waiting = "Dug is waiting at #b#m105030000##k.",
	},
	[59131] = {
		start = {
			pages = { "The temple has three doors, and the monsters ate the keys. I'm not kidding." },
			accept = "Get #bTristan's First Key#k from the Wild Kargos at the first door. Canary will wait by the entrance. Ready?",
		},
		finish = { pages = { "The first door opens to... nothing. The sword isn't here." } },
		waiting = "The Wild Kargos at the #b#m105030100##k have the first key.",
	},
	[59132] = {
		start = {
			pages = { "Then it must be behind the second door. The Tauromacis at the #b#m105030200##k ate that key." },
			accept = "Bring #bTristan's Second Key#k to Minah?",
		},
		finish = { pages = { "Empty too? Hmm. Somebody has been here before us." } },
		waiting = "#bTristan's Second Key#k is inside one of the Tauromacis at the #b#m105030200##k.",
	},
	[59133] = {
		start = {
			pages = { "That leaves the third door, in the #b#m105030400##k. The Taurospears there swallowed the last key." },
			accept = "#bMudry#k keeps watch by the third door. Will you take the key to him?",
		},
		finish = {
			pages = { "The third key! I've waited years for someone to open this door." },
			after = { "The way is open. Tristan's Sword should be inside." },
		},
		waiting = "#bTristan's Third Key#k is inside one of the Taurospears at the #b#m105030400##k.",
	},
	[59134] = {
		start = {
			pages = { "Tristan's dig site is past the door behind me. Nobody has come back out with the sword yet." },
			accept = "Will you bring it out for Dug?",
			yes = { "Press up at the door behind me to go in." },
		},
		finish = { pages = { "You got it?! Tristan's Sword! Let me see that..." } },
		waiting = "#bTristan's Sword#k is somewhere in the dig site behind the third door.",
	},
	[59135] = {
		start = {
			pages = { "Hnnngh! It won't come out. My arms aren't what they used to be." },
			accept = "You try. Use the sword from your inventory and pull it from its scabbard.",
		},
		finish = {
			pages = {
				"Well? What's in it?",
				me("Nothing. The scabbard was empty."),
				"Empty?! All that digging for an empty scabbard...",
			},
			after = { "Go tell Neinheart. At least you did what he asked." },
		},
		waiting = "Use #bTristan's Sword#k and pull it from the scabbard.",
	},
	[59136] = {
		finish = {
			pages = {
				"Neinheart told me you would come. He is... appreciative, in his own way.",
				"Your next task is in #bEl Nath#k. A beggar there calls himself a king, and he has been asking about Triple Volt.",
			},
		},
	},
	[59137] = {
		start = {
			pages = { "Spare a coin? No? Then spare some #b#t4000021##k! The #bJr. Yetis#k have plenty." },
			accept = "Bring me 10 and the king of beggars will tell you a secret.",
		},
		finish = { pages = { "Ahh, warm leather. You're kind, for a hero." } },
		waiting = "Ten #b#t4000021##k from the Jr. Yetis, please.",
	},
	[59138] = {
		start = {
			pages = { "One more wish! The #bDark Jr. Yetis#k and #bDark Pepes#k keep me up all night." },
			accept = "Defeat 100 of each, and I'll sleep like a king.",
		},
		finish = { pages = { "Silence at last. A king needs his rest." } },
		waiting = "A hundred Dark Jr. Yetis and a hundred Dark Pepes. I can still hear them.",
	},
	[59139] = {
		start = {
			pages = { "My last wish, I swear. #bHectors#k and #bWhite Fangs#k howl at me every night." },
			accept = "Bring me 60 #b#t4034023##k. A beggar can sell those for a fortune.",
		},
		finish = { pages = { "Wonderful! Three wishes granted." } },
		waiting = "Sixty #b#t4034023##k. The Hectors and White Fangs have them.",
	},
	[59140] = {
		start = {
			pages = {
				"Fine, here's my secret. I wasn't always a beggar. A party of three robbed me blind. Triple Volt, they call themselves.",
				me("Triple Volt! They were in Sleepywood too!"),
			},
			accept = "There's a strange researcher with a magnifying glass in Sleepywood. #bMinah#k, in the #b#m105020300##k. Ask her for help?",
		},
		finish = { pages = { "Nonvon Leon sent you? I suppose I can lend you my glass. Just this once." } },
		waiting = "Find Minah in the #b#m105020300##k.",
	},
	[59141] = {
		start = {
			pages = { "My magnifying glass finds what the eye misses. Footprints, fibers, crumbs..." },
			accept = "Take it to Nonvon Leon. And bring it back in one piece!",
		},
		finish = { pages = { "Minah's glass! With this, you can track anyone." } },
		waiting = "Nonvon Leon in El Nath is waiting for the #bMagnifying Glass#k.",
	},
	[59142] = {
		start = {
			pages = { "Triple Volt's footprints are all over El Nath, if you know how to look." },
			accept = "Use the glass here in #bEl Nath#k and follow the trail. Will you find them for me?",
		},
		waiting = "Use #bMinah's Magnifying Glass#k here in El Nath and follow the footprints.",
	},
}

talk.quests = quests

local walk: { [number]: { direction.Line } } = {
	[866010500] = {
		as(npcs.mihile, "You must be the one Neinheart mentioned. I am Mihile, Chief Knight of Light. Walk with me."),
		me("Nice to meet you! These are my friends, Eka, Lai, Fort and Arby."),
		as(npcs.eka, "Friends. Not pets. For the record."),
	},
	[866010505] = {
		as(npcs.oz, "Oh! Talking animals? That's adorable! I'm Oz, Chief Knight of Fire."),
		as(npcs.lai, "Adorable? I'll show you adorable."),
		as(npcs.irena, "Don't mind Oz. I'm Irena, Chief Knight of Wind. Neinheart tests everyone, so don't take it to heart."),
	},
	[866010506] = {
		as(npcs.eckhart, "Eckhart, Chief Knight of Darkness. Trust is earned in the field, not in this hallway."),
		me("Then I'll earn it!"),
	},
	[866010508] = {
		as(npcs.hawkeye, "Hah! A kid with a bear! Neinheart's gonna have a fit."),
		as(npcs.fort, "...Do knights eat honey?"),
	},
	[866010509] = {
		as(npcs.evan, "You made it all the way from Henesys! Don't let Neinheart scare you. He's tough on everyone."),
		as(npcs.mihile, "Neinheart's first test is waiting. Meet me in the courtyard and I will tell you more."),
	},
}

talk.walk = walk

talk.excavation = {
	me("So this is Tristan's dig site..."),
	as(npcs.vicky, "Well, well! Look who followed us all the way down here!"),
	as(npcs.vincent, "That sword is ours, kid. Hand it over nice and easy."),
	as(npcs.lai, "Over my striped body!"),
	me("(After a short scuffle, Triple Volt scatters into the dark.)"),
	as(npcs.victor, "This isn't over! Run, run, RUN!"),
	me("They're gone... and there's Tristan's Sword, right where they dropped it!"),
}

talk.conference = {
	as(npcs.neinheart, "An empty scabbard. Someone reached Tristan's Sword long before you did."),
	as(npcs.irena, "Triple Volt, again. If anyone knows where they went, it's that beggar in El Nath. He hears everything."),
	as(npcs.eka, "A beggar king. Sure. Why not."),
	me("Leave it to me. To El Nath!"),
}

talk.trailEnd = {
	me("The footprints stop here... Wait, someone's there!"),
	as(npcs.leonFound, "You found me. Not bad for a beginner tracker."),
	me("Nonvon Leon?! You were the one leaving footprints?"),
	as(npcs.leonFound, "Triple Volt came through here, and I walked over their tracks to see if you could tell them apart. You could."),
	as(npcs.eka, "I KNEW the beggar thing was an act."),
	as(npcs.leonFound, "They work for someone far worse than three clowns. Go back to Ereve and tell Neinheart. The path out is just below."),
}

local trailHints = {
	"(Three sets of footprints, all heading up the cliffs. Use the glass again to keep tracking.)",
	"(The prints get deeper here. Someone was carrying something heavy.)",
	"(A torn scrap of cloth on a rock. They definitely came this way.)",
	"(The trail loops around... and a fourth set of prints joins it. Huh?)",
	"(The footprints lead into a narrow gorge just ahead. One more look through the glass.)",
}

-- The footprint line of the trail field at this index
function talk.trailHint(index: number): { direction.Line }
	return { me(trailHints[index] or trailHints[#trailHints]) }
end

return talk
