--!strict
-- The Kritias story 32490-32524: Say talks, NPC steps, charger, way in
local questTalk = require("lib/quest_talk")

local kritias = {}

kritias.kNotStarted = 0
kritias.kStarted = 1
kritias.kCompleted = 2

local kNotStarted = kritias.kNotStarted
local kStarted = kritias.kStarted
local kCompleted = kritias.kCompleted

kritias.quest = {
	suddenKingdom = 32490,
	passingMuster = 32491,
	costOfEntry = 32492,
	upTheLadder = 32493,
	generalsPet = 32494,
	magicProfessor = 32495,
	paranoidSchoolboy = 32496,
	allHisFault = 32497,
	bloodthirstySchoolgirl = 32498,
	theClerk = 32499,
	missingHistory = 32500,
	gapInTime = 32501,
	audience = 32502,
	implacableMaid = 32503,
	irrepressibleMaid = 32504,
	unbearableMaid = 32505,
	servingBoy = 32506,
	requestOfAPrincess = 32507,
	royalDecoy = 32508,
	revealingRoyalty = 32509,
	royalCook = 32510,
	hungryForWords = 32511,
	feedingTime = 32512,
	undercover = 32513,
	trustMe = 32514,
	behindTheMask = 32515,
	hintFromTheMask = 32516,
	realPrincess = 32517,
	fallenCastle = 32518,
	invasionInvestigation = 32519,
	crackingTheCode = 32520,
	spellBreaking = 32521,
	absentPentacle = 32522,
	questionOfScale = 32523,
	beforeTheStorm = 32524,
}

-- Npc.wz conditions show 2232013-2232018 only at their story step
kritias.npc = {
	neinheart = 1101002,
	isaac = 2232000,
	blundell = 2232002,
	hirrel = 2232003,
	chen = 2232004,
	bianca = 2232005,
	beatrice = 2232006,
	miriam = 2232007,
	parma = 2232008,
	cantor = 2232009,
	michelin = 2232010,
	bernhardt = 2232011,
	ianInn = 2232012,
	ione = 2232013,
	parmaMarket = 2232014,
	cantorMarket = 2232015,
	michelinMarket = 2232016,
	ianMarket = 2232017,
	nitaRevealing = 2232018,
	soldier = 2232200,
}

kritias.item = {
	blueMetal = 4033934,
	kritiasHistory = 4033935,
	mapleWorldHistory = 4033936,
	palaceDishes = 4033940,
	waterVase = 4033941,
	enchantedSpellbook = 4033942,
	charger = 2432002,
	townHallOrb = 2030049,
	ereveOrb = 2030050,
	reportOrb = 2030051,
}

kritias.field = {
	freezingForest2 = 241020218,
	southwesternBarracks = 241020220,
}

-- Every story field 241020xxx has its public twin at 241000xxx
local kPublicFamilyOffset = 20000

-- Check.img 32498 end demand: 300 of mob 8630038
kritias.antiMagicGoal = 300
local kMobCountDigits = 3

local q = kritias.quest
local n = kritias.npc
local items = kritias.item

type Page = questTalk.Page
type Side = questTalk.Side

local me = questTalk.me
local by = questTalk.by

local makeRoom = me("#b(I should make room in my inventory first.)#k")
local notNow = me("#b(I can't do this right now.)#k")

local refusal: questTalk.Refusal = {
	ask = function(quest: Quest): string
		return `Will you take on #b#y{quest.id}##k?`
	end,
	startFailed = "#b(I should make room in my inventory first.)#k",
	completeFailed = "#b(I should make room in my inventory first.)#k",
}

-- The acts run for the speaker, the demand NPC, whoever was clicked
local atNpc: questTalk.SideOptions = { atNpc = true }

type Entry = {
	start: Side?,
	finish: Side?,
	-- Say 1/stop/item or mob: the end NPC while the end demand fails
	waiting: Page?,
	-- Say 1/stop/npc: the start NPC while the quest runs
	reminder: Page?,
}

-- Say.img text, written by the server where a scripted side has none
local talk: { [number]: Entry } = {}

talk[q.suddenKingdom] = {
	start = {
		pages = {
			"A mysterious kingdom has been found near Leafre. I wish for you to investigate it. Assess its potential as an asset... and as a threat.",
			"It lies beyond Leafre's Sky Nest. I can have you sent to the outpost on its southwestern outskirts at once. Will you go?",
		},
		no = "Prepare yourself, then speak to me again. This matter cannot wait long.",
	},
	finish = {
		pages = { "Halt! Who goes there?" },
		yes = { "Boss says we ain't supposed to let any weirdos into #bKritias#k!" },
	},
	reminder = "A mysterious kingdom has been found near Leafre. I wish for you to investigate it. Assess its potential as an asset... and as a threat.",
}

talk[q.passingMuster] = {
	start = {
		pages = {
			"What's all this hooting and hollering? Are we under attack?!\r\n#L0##b(This guy looks like he's in charge! Maybe he'll give you permission to enter.)#l#k",
			"You're from Ereve, are ya? I don't know. You look more like a SPY to me.\r\n#L0##bYou can trust me. Would I lie to you?#l#k",
			"Hmph. My momma once told me actions speak louder than words. You say you're on our side? Prove it.\r\n#L0##bAll right, here we go...#l#k",
			"You must've seen the weapon-shaped monsters flying all over the place.\r\n#L0##b...Yep, every time. EVERY time...#l#k",
			"Those things, now they give me the heebie-jeebies. I'd've had 'em destroyed by now, but most of my men bugged out. I barely have enough soldiers left to keep strangers like you outta town! And it's all those stupid monsters' fault!\r\n#L0##b...and you'll let me through if I eliminate them for you. Right?#l#k",
			"How'd you know? Tell ya what. Take out the #bFrozen Solitudes, Terrors, and Rages,#k and bring me 50 of the items they drop. Then I'll let you join my army as an honorary soldiers.\r\n#L0##bI don't want to be your soldier. I just want to get through!#l#k",
			"...Fine, have it your way! Just get these danged weapons off our backs. I warn you, this won't be easy. The monsters here'll cut you in half before you can blink, and do it again before you can wink. You sure you're up for this?",
		},
		yes = {
			"Great! At the very least, you'll keep 'em busy while we take a quick coffee break. Go hunt down some #bFrozen Solitudes, Terrors, and Rages#k and bring me #b50 Broken Blades (Blue), Broken Hilts (Blue), and Broken Shafts (Blue)#k.",
			"The #bForest of Pain#k is over to the right. You'll find 'em there, all right.",
		},
		no = "Then you ain't getting into this town. After all, I got no way of knowing if you can even be trusted.",
	},
	finish = {
		pages = { "Back already? That was faster than I expected." },
		yes = { "These pieces ain't too bad. Heck, I bet we could put these to use..." },
	},
	waiting = "I need #b50 Broken Blades (Blue), Broken Hilts (Blue), and Broken Shafts (Blue)#k. Each. Just smash up some #bFrozen Solitudes, Terrors, and Rages#k in the #bForest of Pain#k and you'll find 'em.",
}

talk[q.costOfEntry] = {
	start = {
		pages = {
			"By Rhinne's great silky beard, I've got it! I'll use these busted up weapon parts to make bigger, better weapons for the men! Ha, and THAT'S why I'M in charge!\r\n#L0##bGreat. Can I get into town now?#l#k",
			"Hold your dang horses! Get me some more pieces, and I'll let you pass.\r\n#L0##bThat wasn't the deal, man!#l#k",
			"Well, it's the deal now. All you gotta do is defeat some #bFrozen Anxieties and Frozen Vanities#k and bring me #b80 or so of each of the items they drop#k. Do this one simple thing, and I'll let ya through. Deal?",
		},
		yes = {
			"That's the spirit! Just smash apart some #bFrozen Anxieties and Vanities#k and bring me #b80 Broken Bows (Blue)#k and #b80 Broken Feathers (Blue)#k.",
			"You remember where the #bForest of Pain#k is, don't ya? Just head right.",
		},
		no = "You sure about that? This plan could make your career in this army, soldier. Wait, you aren't one of my soldiers, are ya? Shoot, it gets so hard to keep track...",
	},
	-- QuestInfo 2: a soldier calls Isaac over before he can ask for more
	finish = {
		pages = {},
		yes = { me("#b(Isaac looks ready to ask for even more, but one of his soldiers calls him over.)#k") },
	},
	waiting = "#bBroken Bows (Blue) and Broken Feathers (Blue)#k. #b80#k each. It ain't rocket surgery. Head to the #bForest of Pain#k and let instinct take over.",
}

talk[q.upTheLadder] = {
	start = {
		pages = {
			"Yeah... Uh-huh... Yeah...\r\n#L0##bWhat's up?#l#k",
			"The general's heard about you. He wants to see you in person.\r\n#L0##bYour commander?#l#k",
			"Yup. None other then General Blundell, leader of the Kritias Army. He should be hanging 'round the #bNorthern Barracks#k.",
		},
		yes = { "There's no time to waste! Mosey through the Forest of Sorrows quick as you can. The #bNorthern Barracks#k are thereabouts." },
		no = "You gotta get your head screwed on straight! Meeting General Blundell could make your career, soldier! ...Hold on. You ain't one of my men, are you? I keep forgetting...",
	},
	finish = {
		pages = { "You must be #h0#. How delightful!" },
		yes = { "I am General Blundell, but you can just call me buddy. I'm in charge of keeping the baddies out of Kritias." },
	},
	reminder = "Ol' General Blundell's in the #bNorthern Barracks#k. Just head left, through the Forest of Sorrows.",
}

-- 32494 has no start Say and its act gives no Blue Metal
talk[q.generalsPet] = {
	start = {
		pages = {
			"Kritias could use more buddies like you. Folks around here are jumpy since the castle flew off, and a friendly face does wonders.",
			"Why don't you go chat with the townsfolk? Start with #bBeatrice#k, the professor at Kritias's magic college. Show her this #i4033934##b#t4033934##k so she knows ol' Blundy sent you.",
		},
		yes = { "#bBeatrice#k is probably near the academy building. Such a magical lady! The Ranheim Academy is the shiny building to the right of town." },
		no = "No rush, buddy. Come see me when you're ready.",
	},
	finish = {
		pages = { "Excuse me, but I'm quite busy at the moment. These invisible fairy-glyphs won't enspellify themselves, you know!" },
		yes = { "Aha! Blundell sent you." },
	},
	waiting = "Blundell might have sent you. Then again, you might be an inverted doppelganger here to steal my soul's wallet! Do you have anything to prove I can trust you?",
	reminder = "#bBeatrice#k is probably near the academy building. Such a magical lady! The Ranheim Academy is the shiny building to the right of town.",
}

talk[q.magicProfessor] = {
	start = {
		pages = {
			"It will take me quite some time to fully de-intriculate these metal shards. In the meantime, would you speak with my student #bChen#k?",
		},
		no = "Suit yourself. These shards aren't going anywhere, and neither am I.",
	},
	finish = {
		pages = { "I-I'm sorry, okay? I didn't mean it!" },
		yes = { "Professor Beatrice sent you? Gosh... I guess I'm done for..." },
	},
	reminder = "It will take me quite some time to fully de-intriculate these metal shards. In the meantime, would you speak with my student #bChen#k?",
}

talk[q.paranoidSchoolboy] = {
	start = {
		pages = {
			"See, the bad things that've been happening around here are all my fault. It's because I forgot to do my #bhomework#k!\r\n#L0##bIt's so obvious! Why didn't I see it before?#l#k",
			"I feel simply awful! I know I oughta fix my own problems, but I just don't think I'm up to it. But you... Could you fight the corrupted magicians outside the castle and bring me #b100#k pieces of #bBasic Magician's Cloth#k?",
		},
		yes = {
			"Step outside and take the road left, and you'll see #bCorrupted Magic Forest 1#k. Collect #b100#k clothing pieces from #bCorrupted Basic Magicians#k and bring them to me.",
			"This'll save Kritias. I'm sure of it! Golly gee, I'll be a great big hero if we pull this off!",
		},
		no = "You don't think I should fix my own problems, do you? Golly, I'd just make things worse!",
	},
	finish = {
		pages = { "You sure are quick, hero. Thanks!" },
		yes = { "Yay, my homework! I'll turn this in to Professor Beatrice right away!" },
	},
	waiting = "The #bCorrupted Basic Magicians#k are in #bCorrupted Magic Forest 1#k. Bring me #b100#k pieces of their clothes. I'll be here, thinking cheery thoughts about you.",
}

talk[q.allHisFault] = {
	start = {
		pages = {
			"It didn't work? Gosh, where did I go wrong?\r\nOh, hi! Thanks for helping me before. I thought things'd go back to normal, but... but... Sigh.",
			"I skipped school 'cause I didn't have my homework done. I secretly wished the academy would blow up so I wouldn't have to do it. And guess what?",
			"That very day, the Black Mage attacked! See? This is all my fault! I never wanted anybody to get hurt, but I've got this awful power...",
			"That's why I got you to help me with my homework! I figured if I turned it in, everything would go back to normal! Professor B gave me a gold star, but the academy's still closed!",
			"So that's that. You know my dark secret.\r\nThe academy wasn't even that bad. I just didn't like homework, that's all! Golly gee...",
			"At least #bBianca's#k having a good ol' time. Have you met her? That girl's super scary with a capital S!",
		},
		yes = {
			"What is #bBianca#k up to, anyway? She's usually sleeping through class, but now she's super hyper. You don't think... She isn't the #bBlack Mage in disguise#k, is she?!",
			"Wh-what if it's true?!\r\nOh gosh, this could be my chance to be a big old hero...!",
		},
		no = "At least she didn't make the school blow up.\r\nI can't even use the cafeteria. I'm hungry. I haven't had magic tater tots in ages!",
	},
	finish = {
		pages = { "Hey there, fresh meat. You aren't a student here, are you?" },
		yes = { "You're from Ereve, eh? Yeah, I know that turf." },
	},
	reminder = "#bBianca#k is the girl right next to me. She must be up to something! Golly, I hope she isn't an evil mastermind in disguise!",
}

talk[q.bloodthirstySchoolgirl] = {
	start = {
		pages = {
			"You look pretty tough. You see the monsters outside the village? When you knock them out, sometimes they drop lumps that look like this: #i2432001#.",
			"It's called #b#t2432001##k, and it's made of sweet, sweet anti-magic.\r\nAnd it just so happens you can extract anti-magic from them if you have a handy #i2432002##b#t2432002##k.",
			"Anti-magic's the lifeblood of Kritias. If I got my hands on a good source of the stuff, I could make a weapon that'd blow your socks off.",
			"So what say you and I make a little business arrangement. You interested in collecting #banti-magic#k from the #bburning#k monsters?",
		},
		yes = {
			"Yeah, that's what I thought.\r\nHead over to the #bForest of Laments#k and fight the #bburning#k monsters. When you've got 300 points worth of Anti-Magic Stones, bring them to me.",
			"Double-click on the #b#t2432002##k I gave you, and you'll see how much anti-magic you've got.\r\nBelieve you me, I'd love to be out there beating on monsters myself. But whenever I try to leave town, Dostov sends me right back home!",
		},
		no = "That's a shame. A real shame.\r\nI thought you had a future in this town. But if you don't want to combine your brawn with my brains, well... It's your loss.",
	},
	finish = {
		pages = { "That'll do. Now, what kind of weapon shall I make?" },
		yes = {
			"Here. I want you to have this #b#t2432000##k. You earned it. ",
			"You want to know about Kritias? What do I look like, a tourist kiosk? I don't have time for history classes.",
		},
	},
	waiting = "All you got to do is defeat the #bburning#k monsters in the Forest of Laments and pick up #b300 points#k worth of #banti-magic#k. Just don't lose the #b#t2432002##k I gave you!",
}

talk[q.theClerk] = {
	start = {
		pages = { "If you're so big on Kritias's history, why don't you bug #bHirrel#k about it? He's the big brain over at town hall." },
		yes = { "Just head west. You'll find Hirrel hanging outside town hall. He's been going crazy ever since the academy got shut down. Seems the egghead misses our library..." },
		no = "Oh, so you DON'T care. Well. Neither do I!",
	},
	finish = {
		pages = {
			"You aren't on my friends registry. And you aren't on the visitor registry, either. I should know, for I'm the head clerk!\r\n#L0##b(You explain everything that's happened, then you ask him why there are no records of this kingdom anywhere else in Maple World.)#l#k",
			"No records of our existence? Inconceivable! Why, if there were no records of Kritias, I'd have recorded it!",
		},
		yes = { "This is simply too absurd. Please give me a moment to compose myself..." },
	},
	reminder = "What're you looking at me for? Go find Hirrel. He's on the west side, near the town hall.",
}

talk[q.missingHistory] = {
	start = {
		pages = {
			"I've checked my facts and configurated my figures, and I've come to one conclusion: You are from the future.\r\nOR, and hear me out here: The Black Mage froze you in time.",
			"I think I would've noted such an event. In either case, if the outside world has forgotten us, then I'm sure there are many things about the outside world that are missing from my records!",
			"I have a humble request. I want you to deliver this copy of Kritias History to Ereve. I want to know what we've missed, so in exchange, I hope to receive a history of Maple World from the outside.",
		},
		yes = {
			"Take this #i4033935##b#t4033935##k, and these 2 #i2030049##b Transport Orbs#k. One will take you to Ereve, and the other will bring you back to Kritias. Make sure you use the right one at the right time!",
			"I hope you succeed. I do hate a gap in the record.",
		},
		no = "I'll add your answer to my disappointment registry. If you change your mind, I have a #bTransport Orb#k to get you there and back quickly.",
	},
	finish = {
		pages = { "Have you visited the mysterious kingdom?" },
		yes = { "Intriguing. It doesn't look so old, but the contents of this book are hundreds of years out of date." },
	},
	waiting = "It would appear your visit was less than fruitful.",
	reminder = "Please deliver the Kritias History to Ereve. Surely they must have someone as meticulous as I. Perhaps they can help us find out how long Kritias has been frozen in time.",
}

talk[q.gapInTime] = {
	start = {
		pages = {
			"Very few records remain of the war against the Black Mage. A long time has passed since then, and many records were destroyed in the war itself.",
			"Such is the fate of our records of Kritias. I can recall only one mention of the kingdom in our history: #bAs an example to others, the Black Mage removed an entire kingdom from existence.#k",
			"Assuming this is Kritias, then the town itself is living history. A kingdom come from the past. Perhaps my copy of #i4033936##b#t4033936##k will help bring them up to speed.",
		},
		yes = {
			"Even more pressing, I'd like to learn by what means the Black Mage accomplished this. To pluck an entire kingdom out of existence for several centuries... Impressive, to say the least.",
			"Continue your investigation. Learn what the Black Mage is after and determine the nature of the castle floating above Kritias.",
		},
		no = "I understand that you don't want to spend your time giving history lessons to an entire town, but aren't you the least bit curious as to WHY the Black Mage has targeted this community?",
	},
	finish = {
		pages = { "This book contains the history we've missed? Just what I've been looking for." },
		yes = { "Yes, yes, good. I'll file this information into my brain straight away. I can't believe it's truly been centuries..." },
	},
	waiting = "You're... empty-handed. I thought you were going to bring me something. I'll have to file you under 'unreliable' now.",
	reminder = "Deliver #i4033936##t4033936# to the clerk in Kritias.",
}

-- 32502 has no end Say, so Parma steps in as 32503 begins
talk[q.audience] = {
	start = {
		pages = {
			"This was most informative, but I still have plenty of mysteries to check off my list. For instance, why is there a #bcastle floating in the sky#k? We're pretty knowledgeable about magic around here, but I've never seen anything like that.",
			"If you want to know more about that, I'd ask the #bpeople who fled the castle#k. They've taken refuge in the marketplace. Since they saw it firsthand, they may know something I don't.",
		},
		yes = {
			"The #bmarketplace#k is north of here. I think the royal family and their servants are staying at the inn.",
			"I've heard the #bprincess#k made it out, but the king is nowhere to be seen. I'd start by talking with her.",
		},
		no = "Aren't you at least a little curious?",
	},
	finish = {
		pages = { "Oh! A v-visitor? Um... I mean, greetings. I am Princess Miriam of Kritias." },
		yes = { me("#b(Before you can say another word, a stern little maid bustles over.)#k") },
	},
	reminder = "You should be able to find the princess at the marketplace in north of the village. I'm sure she's staying at the #binn#k with the other survivors.",
}

talk[q.implacableMaid] = {
	start = {
		pages = {
			"Hold it RIGHT there! Her Highness is extremely exhausted. If you MUST speak to her, you'll have to make an official request for an audience.\r\n#L0##bI hereby make an official request for an audience.#l#k",
			"Not so fast! First, you must pass a rigorous screening process, wherein I will test your worthiness, uprightness, and nobility. IF you pass, THEN I shall entertain your request to see the princess.\r\n#L0##bAll right. I guess I'll practice my curtsy...#l#k",
			"The first test of nobility will send you into the Corrupted Magic Forest to fight evil magicians. Are you prepared to show off your skills as a noble?",
		},
		yes = {
			"Off you go to #bCorrupted Magic Forest 2#k. Eliminate the Corrupted Intermediate Magicians and bring me... Oh, I don't know, #b150 strips of Intermediate Magician's Cloth#k. This is all very official, I swear!",
			"A trail through the #bForest of Laments 2#k northeast of town leads to Corrupted Magic Forest 2. Take the portal north of the marketplace and turn right. And do try not to get lost.",
		},
		no = "I'll have you know that the ability to punch magicians is paramount to being a good noble! Who are you going to believe, your brain or a maid?",
	},
	finish = {
		pages = { "Oh... You have them... " },
		yes = { "I'll take those. Th-thank you for your time, adventurer. You may be on your way now..." },
	},
	waiting = "If you insist on pursuing this test, you can find #bIntermediate Magician's Cloth#k on the Corrupted Intermediate Magicians in the #bCorrupted Magic Forest 2#k. Bring back #b150#k pieces.",
}

talk[q.irrepressibleMaid] = {
	start = {
		pages = {
			"...Yes? Why are you still here?\r\n#L0##bCan I see the princess now?#l#k",
			"You leave me no choice... Those cloths weren't enough! Now I need... I need... #b150 Broken Shafts (Red)#k!\r\n#L0##bHow does this prove I'm worthy, anyway?#l#k",
			"Do not question the traditional and most definitely real rituals of our kingdom! To meet the princess, you must prove your ability to... courteously... eliminate monsters. Well? Do you accept this challenge?",
		},
		yes = { "Very well... You can get #bBroken Shafts (Red)#k from #bBurning Rage#k in #bForest of Laments 3#k. Bring back #b150#k of them." },
		no = "Good. Excellent! Leave us, now, and don't think about seeing the princess again.",
	},
	finish = {
		pages = { "Back so soon? A pity." },
		yes = { "I-I mean, you are doing well in this... Ahem... Very legitimate quest." },
	},
	waiting = "You can get #bBroken Shafts (Red)#k from #bBurning Rage#k in #bForest of Laments 3#k. Bring back #b150#k of them.",
}

talk[q.unbearableMaid] = {
	start = {
		pages = {
			"Fine, fine. You pass. But the princess is too tired to hold an audience today. Now run along.\r\n#L0##bBut I passed your tests!#l#k",
			"You expect the princess to entertain you when she's tired? You really are an uncouth beast!",
		},
		yes = { "I'm glad you understand. The poor dear really has been through a lot." },
		no = "Yes, you are! Only an uncouth beast would say 'no' to me!",
	},
	finish = {
		pages = { "Hey, stranger. I heard you talking to that maid earlier when I was, uh, doing my bicep curls. I got a real manly idea about how to get you an audience. Want to hear it?" },
		yes = { "I'm #bIan#k the serving boy, and don't you forget it." },
	},
	reminder = me("#b(At this rate, you'll never see the princess. You need to find another way... a manlier way. Try asking that manly-looking serving boy, Ian.)#k"),
}

talk[q.servingBoy] = {
	start = {
		pages = {
			"Sorry that maid was so rude to you. Women, am I right? I mean, she's just trying to keep the princess safe. She takes it a little too far is all.",
			"She'll never let you see the princess, though. But I have an idea. Are you ready to do things the manly way?",
		},
		yes = { "#bCliff#k over there sells #bFancy Handkerchiefs#k. Give one to Parma and say it's for the princess. She'll run off, and then you can sneak over to meet the princess. " },
		no = "So you DON'T want to meet the princess? I see...",
	},
	finish = {
		pages = {
			"You again? As I've already told you, the princess will not be seeing anyone today.\r\n#L0##bI have an offering for the princess.#l#k",
			"This handkerchief... It's her favorite. Yes, she'll want this right away. No time to waste! Excuse me!",
		},
		yes = { me("#b(Parma scuttles away. But the princess is in the other direction... Odd. But this is your chance to talk to Princess Miriam!)#k") },
	},
	waiting = "I insist you leave at once. The princess must get her rest, and I won't have you breathing her precious air.",
	reminder = "You'll want to get that #bFancy Handkerchief#k from #bCliff#k, then hand it to Parma.",
}

talk[q.requestOfAPrincess] = {
	start = {
		pages = {
			"You're the odd one who kept buggin' Parma, aren't ya? I-I mean... Approach, adventurer. Let me see your face.\r\n#L0##b(Her hands are trembling.)#l#k",
			"Oh... E-excuse me, hero. This has all b-been so frightening, and to make things worse, I lost my comb when I fled the castle. Pop made me that comb!\r\n#L0##bComb?#l#k",
			"You're a hero, right? Could you fetch my #bWorn Wooden Comb#k from the woods? Please? Pretty please?",
		},
		yes = {
			"Oh, thank you! I lost my #i4033938##b#t4033938##k somewhere near the #bForest of Laments#k.",
			"I thought I'd never see it again. If you get it back to me, you'll be my hero!",
		},
		no = "I understand. Why'd you risk your life for a nobody like me? I mean, a princess like me?",
	},
	finish = {
		pages = { "Did you find my comb?" },
		yes = { "I know it's nothing fancy, but I love this comb. Thank you." },
	},
	waiting = "I lost my #i4033938##b#t4033938##k near the #bForest of Laments#k. I bet a nasty old monster took it.",
}

talk[q.royalDecoy] = {
	start = {
		pages = {
			"I can't take this anymore! #h0#, I have a horrible secret... I'm no princess!\r\n#L0##bYou're not the princess?#l#k",
			"We still don't know what happened to the king, and we wanted to keep the princess safe, so they made me put on this fancy dress and pretend to be the princess instead. But I'm just a maid! Trust me, I don't wanna be a princess!\r\n#L0##bWhere's the real princess, then?#l#k",
			"I-I can't tell you that! What if you're a bad person? Oh no, I shouldn't have spilled my guts to you just now! Parma's coming back... Quick, act like you don't know nothing!",
		},
		no = "C'mon, Parma's almost here. I shouldn't be talking to you!",
	},
	finish = {
		pages = {},
		yes = { "You were nice to me. I appreciate that, I really do. If you really wanna help, save Kritias!" },
	},
}

talk[q.royalCook] = {
	start = {
		pages = {
			"Hello, morsel! I am Michelin, the mightiest cook, and I have a job for you!",
			"I escaped the castle with my life, but all of my ingredients were left to fend for themselves. I want to make my famous fish-finger souffle, but all of the ingredients here are utterly bizarre. What is a 'car-rot,' anyway?",
			"They say there's a famous cookbook called #b#r100 Palace Dishes#n#k. The recipes inside are supposed to make meals fit for a king using ingredients barely fit for a commoner!",
			"#bHirrel#k over at town hall is supposed to be some sort of book-genius. I bet he's hiding that book somewhere! Get it for me so I can make munchies!",
		},
		yes = { "Marvelous! #bHirrel#k is probably outside town hall!" },
		no = "Don't you... don't you like munchies?\r\nFine. I'll just have to bake a #h0# pie, instead!",
	},
	finish = {
		pages = { "Did you ever find out where the princess was filed away?" },
		yes = { "Palace Dishes? I see..." },
	},
	reminder = "No, no, get the book from Hirrel, not me! You adventurer types sure do confuse easily, don't you?",
}

talk[q.hungryForWords] = {
	start = {
		pages = {
			"How odd. It just so happens that I managed to save a single book from the Ranheim Academy's library the day of the attack. That book was #b100 Palace Dishes#k.\r\n#L0##bGreat! Michelin is looking for that book.#l#k",
			"I'm sure he'd make better use of it than me, but...\r\n#L0##bBut what?#l#k",
			"This is the only book I have. I'm sorry, but I just can't give it away.\r\n#L0##bWhat're you talking about? You gave me that history book without a second thought earlier!#l#k",
			"That old thing? I committed it to memory years ago. But with the library closed, this cookbook is the only thing I have to read that I haven't memorized yet...\r\n#L0##b...#l#k",
			"Then again, I also would like to eat something nice. Why don't we make a deal? Bring me #b10 Black Spellbooks#k from the #bCorrupted Advanced Magicians#k. In exchange, I'll give you the cookbook! ",
		},
		yes = { "The #bCorrupted Advanced Magicians#k should be in the #bCorrupted Magic Forest 3#k. Bring me #b10 Black Spellbooks#k, please." },
		no = "Imagine how I feel! All the world's books to choose from, and I pick up a COOKBOOK? But it's all I have. You don't honestly expect me to go on without anything to read, do you?",
	},
	finish = {
		pages = {
			"You got them. Thank you!\r\n#L0##bSure, but these books are all gibberish...#l#k",
			"Sure, sure, that's fine. Books are books.\r\n#L0##b...#l#k",
			"It simply means these will take longer to memorize. It's a win-win!",
		},
		yes = { "I'll go grab that cookbook." },
	},
	waiting = "You can get #bBlack Spellbooks#k by defeating #bCorrupted Advanced Magicians#k in the #bCorrupted Magic Forest 3#k. I think about #b10#k volumes should keep me occupied for a while.",
}

talk[q.feedingTime] = {
	start = {
		pages = { "Here it is, #i4033940##b#t4033940##k." },
		yes = { "Run along to Michelin. I've got some reading to do." },
		no = "You don't need it? Michelin must be waiting for you! I mean, I can always use more books for myself...",
	},
	finish = {
		pages = { "This is... could it be?! #i4033940##b#e#t4033940##n#k! Where have you been all my life?!" },
		yes = { "The #bprincess was right#k! You ARE a true hero! Only a true hero would fetch a cookbook for me, after all!" },
	},
	reminder = "Michelin is probably at the marketplace inn. Check with the other castle workers.",
}

talk[q.undercover] = {
	start = {
		pages = {
			"Now I can cook some tasty dishes made of car-rots and chik-ken! \r\n#L0##bWait a minute. You know who the princess is?#l#k",
			"Yes, and I know you're looking for her. But we need to keep our dear princess safe. What kind of chef would I be if I betrayed her?\r\n#L0##bCan't you at least give me a hint?#l#k",
			"You're good people. I can tell. I won't spill the princess's identity, but I can point you in the direction of someone who can.",
		},
		yes = { "Look for a creepy guy named #bBernhardt#k. Talk to him and you'll be a step closer to meeting the princess." },
		no = "Suit yourself! I've got a whole cookbook of recipes to explore. Next I'm trying chik-ken eyes scream!",
	},
	finish = {
		pages = { "Sigh..." },
		yes = { "Halt! Who goes there? I mean, don't mind me, I'm just a nobody!" },
	},
	reminder = "#bBernhardt#k is creeping around with a hood over his head. Talk to him and you'll be a step closer to meeting the princess.",
}

talk[q.trustMe] = {
	start = {
		pages = {
			"Say, you wouldn't be interested in helping a perfect stranger with a violent and dangerous task, would you?\r\n#L0##bWould I ever!#l#k",
			"You see all those beasties outside Kritias? They're up to no good, let me tell you. Unlike me, who's perfectly normal and trustworthy. Beatrice says they're #bpeople's darkest feelings given physical form#k.\r\n#L0##bThat would explain their names.#l#k",
			"That's right. #bTerror#k... #bAnxiety#k... Those monsters got people feeling suspicious. Heck, even I'M getting scared looks, and I'm a completely upright and normal citizen!\r\n#L0##b...Sure you are, buddy.#l#k",
			"I can't go anywhere 'cause I'm on duty... I mean, busy loitering, but people keep calling me names. Stalker, creep, serial killer. You know, the usual. \r\n#L0##bY-yeah... The usual...#l#k",
			"Maybe if you defeat the #bPermeating Terrors and Permeating Anxieties#k in the #bForest of Sorrows#k, people'll lighten up towards me. What do ya say?",
		},
		yes = {
			"Thanks. You're a true friend to the roy... to no one. To me. You're a friend to me.",
			"Please eliminate 100 #bPermeating Terrors#k and 100 #bPermeating Anxieties#k. They appear in #bForest of Sorrows 2 and Forest of Sorrow 4#k. Even saying their name out loud makes me shudder.",
		},
		no = "Dang it! If I weren't such a normal and unofficial fellow, you'd be in serious trouble for refusing to serve the kingdom!",
	},
	finish = {
		pages = { "Ah, it's good to see you, citizen. Fellow citizen. I am also a citizen, after all." },
		yes = {
			"I think I can trust you. Even though I look like a normal guy, I'm actually on a top-secret mission!",
			"That's why I'm stuck here. I'd love to crack some monster skulls, but I've gotta stay here and keep her safe.",
			"Thank goodness for adventurers like you, helping out the roya-er, top-secret fellows like me!",
		},
	},
	waiting = "Please eliminate 100 #bPermeating Terrors#k and 100 #bPermeating Anxieties#k. They appear in #bForest of Sorrows 2 and Forest of Sorrow 4#k. Even saying their name out loud makes me shudder.",
}

talk[q.behindTheMask] = {
	start = {
		pages = {
			"Bernhardt must be here protecting the princess. #b#eShe must be nearby.#n#k You're sure of it!",
			"You already talked to everyone... #bexcept for that one.#k",
			"#bCantor#k! The person in the mask! What gender is that person, anyway? They might be a lady! It wouldn't hurt to check them out.",
		},
		yes = { "Talk to Cantor in front of the inn." },
		no = "Why are you looking for the princess, anyway? Can you even remember? You decide to drink some juice and watch the sunset instead.",
		player = true,
	},
	finish = {
		pages = { "I've heard of you. What can I do you for?" },
		yes = { "So, you're looking for a princess..." },
	},
}

-- The Ian line is the String.wz d0 of 2232017
talk[q.hintFromTheMask] = {
	start = {
		pages = {
			"You didn't think I was the princess, did you?\r\n#L0##bI guess you don't sound like a princess.#l#k",
			"We've been watching you run back and forth, trying to solve this mystery. Perhaps it's time to show you what's behind the curtain.\r\n#L0##bWhat's that supposed to mean?#l#k",
			"Take this #i4033941##b#t4033941##k. It's nice and full of water, so I want you to pour it all over #bBernhardt#k.",
		},
		yes = { "Wonderful! Do the deed and watch the scene unfold." },
		no = "What's the matter, you allergic to fun? A little water won't melt him. Probably. ",
	},
	finish = {
		pages = {
			me("#b(You pour the vase of water all over Bernhardt.)#k"),
			"Gah! Wh-what was that for?! I'm just an ordinary fella out for a walk!",
			by(n.ianMarket, "Bernhardt, are you okay?"),
		},
		yes = { me("#b(Ian hands Bernhardt a handkerchief to dry off. It looks just like the Fancy Handkerchief you gave Parma...)#k") },
	},
	waiting = "No time to talk. Too busy looking inconspicuous.",
	reminder = "Pour the water in this vase over our shady knight friend.",
}

talk[q.realPrincess] = {
	start = {
		pages = {
			"Why did you pour water on Bernhardt?\r\n#L0##bWhy do you have that handkerchief?#l#k",
			"Ha... You caught me. Give me a second to get my head straight.",
		},
		yes = { "So, here we are." },
		no = "Ha, just give me a moment.",
	},
	finish = {
		pages = { "I wish to formally introduce myself." },
		yes = { "I am #bIone de Kritias#k, crown princess of Kritias. But you may call me Ione." },
	},
}

talk[q.fallenCastle] = {
	start = {
		pages = {
			"I hope I didn't put you out. We lost the castle and even my father is missing... We aren't sure who we can trust. \r\n#L0##bTell me what happened.#l#k",
			"It's all a blur, but I'll tell you what I can.",
		},
		no = "Talk to me when you're ready. You've earned the right to whatever answers I can give you.",
	},
	finish = {
		pages = {},
		yes = {
			"We thought we were ready for the Black Mage. We weren't.",
			"When he realized we couldn't win, my father ordered an evacuation of the city. We were to escape to a refuge outside of the castle, but the instant we stepped into the open air...",
			"#bA dazzling light engulfed the castle.#k That castle has been my home for as long as I can remember. I was born in that castle. And right before my eyes, it lifted off into the air and vanished in the clouds. But we didn't even have time to mourn. The Black Mage's forces were coming.",
			"We escaped, but our lives would never be the same...",
			"We still don't know what became of my father. The Black Mage must be holding him prisoner. That's why I have to keep my identity a secret... he might come after me next.",
			"You've proven I can trust you, but our enemies are everywhere. I'm going to put my disguise back on. Please pretend that I'm merely #bIan#k the serving boy.",
		},
	},
}

talk[q.invasionInvestigation] = {
	start = {
		pages = {
			"My father's disappearance isn't the only mystery. #bWhy did the Black Mage invade Kritias?#k #bWhy is the castle floating in the sky?#k \r\n#L0##bHe must be after something unique to Kritias.#l#k",
			"Kritias has always been known for its magic. Students would travel from all over to study at the #bRanheim Academy#k. Was he after our magic...?\r\n#L0##bWhat kind of magic is it?#l#k",
			"Magic isn't exactly my area of expertise. Hirrel will know more about Kritias's history and Beatrice can tell you about magic. \r\nI suggest you begin with #bHirrel#k. He may know what the Black Mage is after.",
		},
		yes = { "#bHirrel#k is near the town hall. I think he can answer any questions you have about Kritias." },
		no = "I'm sorry, but that's all I know.",
	},
	finish = {
		pages = { "#h0#. I've been looking for you." },
		yes = { "What a pleasant surprise. I was just looking for you. Welcome!" },
	},
	reminder = "Hirrel is near the town hall. Now, if you'll excuse me, I must return to my... serving boy duties.",
}

talk[q.crackingTheCode] = {
	start = {
		pages = {
			"It's the spellbooks you brought me. I can't read them at all!\r\n#L0##b...I told you so.#l#k",
			"You misunderstand. I thought the books were in code, but it turns out they're enchanted.\r\n#L0##bEnchanted how?#l#k",
			"The spell jumbles up all the words. Do you know how hard it is to file books properly when they're all in gibberish? If they went through these lengths to hide the contents of these books, then imagine what secrets they must contain!\r\n#L0##bThey might explain what the Black Mage is after!#l#k",
			"Such a discovery would be vital to the updated history of Kritias I'm working on... \r\nCould you take this book to #bBeatrice#k at the academy?",
		},
		yes = { "I'd have broken the spell on this book myself if I could, but we're going to need #bBeatrice's#k help to make sense of it all." },
		no = "Hmph. I'm filing your response in my 'unhelpful' folder.",
	},
	finish = {
		pages = { "#h0#! I've just finished roto-synchronizing those metal samples you brought me. As I was about to tell General Blundell..." },
		yes = { "I see you have something new for me." },
	},
	waiting = "Is something wrong?",
	reminder = "Beatrice will be around the Ranheim Academy.",
}

talk[q.spellBreaking] = {
	start = {
		pages = {
			"Will you look at that? A spell wrapped around a spell wrapped around a spellbook. Try to break the one, and the other will explode...\r\n#L0##bSo we can't break the spell?#l#k",
			"Not by force, unless you want to cause a blast that will knock the trans-universal axes into a extra-mythic spin.\r\nBut maybe we don't have to break the spell. After all, the magicians carrying these books read them somehow, didn't they?\r\n#L0##bBut how?#l#k",
			"I would imagine they used #bMagic Orbs#k as a sort of key. Those doodads are handy for storing all manner of spells.\r\n#L0##bThen we need their Magic Orbs.#l#k",
			"That's right. You got these from #bCorrupted Advanced Magicians#k? Then they'll have the orbs we need. Bring me some #bMagic Orbs#k from the #bCorrupted Advanced Magicians#k and I'll see what I can do.",
		},
		yes = {
			"It'll be hard to know which Magic Orb will unlock these books, so grab as many as you can.",
			"The more, the better. Let's start with #b20#k.",
		},
		no = "As you wish. It's no skin off my chakras.",
	},
	finish = {
		pages = { "All right! Hand them over." },
		yes = { "One of these orbs should decentrify the spell's energetic matrix. \r\n...\r\n... ...\r\n... ... ... Got it." },
	},
	waiting = "#bCorrupted Advanced Magicians#k wander about the #bCorrupted Magic Forest 3#k. They had the spellbooks, so they must have the #bMagic Orbs#k too.",
}

talk[q.absentPentacle] = {
	start = {
		pages = {
			"Interesting. This spellbook makes many references to a pentacle. A rather powerful one. \r\n#L0##bI haven't seen any pentacles around Kritias, though.#l#k",
			"Indeed. I've seen hexes, bedazzlements, and a cross-eyed pixie, but no pentacles... Unless...\r\n#L0##bUnless?#l#k",
			"It can't be. Could it? #h0#, would you be a dear and bring me some #bTower Fragments#k from outside of town?",
		},
		yes = { "The #bPermeating#k monsters in the #bForest of Sorrows#k have probably picked up fragments from the castle walls. I'll need, say, #b30 Tower Fragments#k to confirm my theory." },
		no = "I'm sure you have plenty of other things to do, but if I'm right, well... You're missing out on a VERY big reveal!",
	},
	finish = {
		pages = { "It's a shame to see the castle in this state." },
		yes = { "Good, they still have some magical resonance left. Let me get my mystical magnifying glass..." },
	},
	waiting = "Defeat #bPermeating#k monsters in the #bForest of Sorrows#k and bring me #b30 Tower Fragments#k.",
}

talk[q.questionOfScale] = {
	start = {
		pages = {
			"Just as I feared... Kritias's castle is the pentacle. \r\nOr rather, it's the #bcenter of the pentacle#k.\r\n#L0##bWait, just how big is this pentacle thing?#l#k",
			"Based on these auric reverberations, the pentacle covers the entire kingdom. The Black Mage is trying to convert #ball of Kritias into a pentacle#k.\r\n#L0##bWh-what would he need a pentacle that big for?!#l#k",
			"It's hard to say. Size doesn't necessarily equal power, but it's no ordinary spell he's weaving, that's certain. A pentacle that size could affect the fate of all of Maple World.\r\n#L0##bThis is why he invaded Kritias. And this is why he returned Kritias to Maple World now.#l#k",
			"You're right. Whatever the Black Mage is about to do... Kritias isn't ready. Please, I beg you. Return to Ereve and tell them what's happening. Surely they will help us!",
		},
		yes = { "This #bMagic Orb#k will teleport you to Ereve. Please, hurry. Who knows when the Black Mage will show his hand?" },
		no = "No... You aren't abandoning us to our fate, are you? After you've come this far with us? We must brave this together! If for no other reason, think of your karma!",
	},
	finish = {
		pages = { "I was wondering when you'd be back. Report." },
		yes = { "Converting an entire kingdom into a massive pentacle? Outrageous." },
	},
	reminder = "If the Black Mage completes this pentacle, it'll be unlike anything we've ever seen before. Please let Neinheart in Ereve know.",
}

talk[q.beforeTheStorm] = {
	start = {
		pages = {
			"I see. The Black Mage never destroyed Kritias, but rather stuck it into subspace until he could complete his plan.",
			"Now that the Black Mage is back, he's brought Kritias back with him. He'll turn the whole kingdom into a #bweapon against Maple World.#k",
			"We must keep a close eye on Kritias. #h0#, I want you to return there and prevent the pentacle from being completed.",
		},
		no = "This is the most dangerous mission I've ever assigned you. I won't force you to accept it. ",
	},
	finish = {
		pages = {},
		yes = {
			"This is the most dangerous mission I've ever assigned you. We must stop the Black Mage's designs on Kritias at all costs.",
			"Pay close attention to the situation in Kritias. If the Black Mage's forces appear, hold them off, no matter the cost.",
		},
	},
}

-- Check.img demand NPCs, none for the self starts 32509 and 32515
local startNpc: { [number]: number } = {
	[q.suddenKingdom] = n.neinheart,
	[q.passingMuster] = n.isaac,
	[q.costOfEntry] = n.isaac,
	[q.upTheLadder] = n.isaac,
	[q.generalsPet] = n.blundell,
	[q.magicProfessor] = n.beatrice,
	[q.paranoidSchoolboy] = n.chen,
	[q.allHisFault] = n.chen,
	[q.bloodthirstySchoolgirl] = n.bianca,
	[q.theClerk] = n.bianca,
	[q.missingHistory] = n.hirrel,
	[q.gapInTime] = n.neinheart,
	[q.audience] = n.hirrel,
	[q.implacableMaid] = n.parma,
	[q.irrepressibleMaid] = n.parma,
	[q.unbearableMaid] = n.parma,
	[q.servingBoy] = n.ianInn,
	[q.requestOfAPrincess] = n.miriam,
	[q.royalDecoy] = n.miriam,
	[q.royalCook] = n.michelin,
	[q.hungryForWords] = n.hirrel,
	[q.feedingTime] = n.hirrel,
	[q.undercover] = n.michelin,
	[q.trustMe] = n.bernhardt,
	[q.hintFromTheMask] = n.cantor,
	[q.realPrincess] = n.ianMarket,
	[q.fallenCastle] = n.ione,
	[q.invasionInvestigation] = n.ione,
	[q.crackingTheCode] = n.hirrel,
	[q.spellBreaking] = n.beatrice,
	[q.absentPentacle] = n.beatrice,
	[q.questionOfScale] = n.beatrice,
	[q.beforeTheStorm] = n.neinheart,
}

local endNpc: { [number]: number } = {
	[q.suddenKingdom] = n.soldier,
	[q.passingMuster] = n.isaac,
	[q.costOfEntry] = n.isaac,
	[q.upTheLadder] = n.blundell,
	[q.generalsPet] = n.beatrice,
	[q.magicProfessor] = n.chen,
	[q.paranoidSchoolboy] = n.chen,
	[q.allHisFault] = n.bianca,
	[q.bloodthirstySchoolgirl] = n.bianca,
	[q.theClerk] = n.hirrel,
	[q.missingHistory] = n.neinheart,
	[q.gapInTime] = n.hirrel,
	[q.audience] = n.miriam,
	[q.implacableMaid] = n.parma,
	[q.irrepressibleMaid] = n.parma,
	[q.unbearableMaid] = n.ianInn,
	[q.servingBoy] = n.parma,
	[q.requestOfAPrincess] = n.miriam,
	[q.royalDecoy] = n.miriam,
	[q.royalCook] = n.hirrel,
	[q.hungryForWords] = n.hirrel,
	[q.feedingTime] = n.michelin,
	[q.undercover] = n.bernhardt,
	[q.trustMe] = n.bernhardt,
	[q.behindTheMask] = n.cantor,
	[q.hintFromTheMask] = n.bernhardt,
	[q.realPrincess] = n.ione,
	[q.fallenCastle] = n.ione,
	[q.invasionInvestigation] = n.hirrel,
	[q.crackingTheCode] = n.beatrice,
	[q.spellBreaking] = n.beatrice,
	[q.absentPentacle] = n.beatrice,
	[q.questionOfScale] = n.neinheart,
	[q.beforeTheStorm] = n.neinheart,
}

-- The demand NPC speaks and the act runs for it, so a twin can stand in
local function as(npc: Npc, id: number?): Npc
	if id == nil or npc.id == id then
		return npc
	end
	return npc:speaker(id)
end

local function sideOf(questId: number, finish: boolean): Side?
	local entry = talk[questId]
	if entry == nil then
		return nil
	end
	return if finish then entry.finish else entry.start
end

export type Handler = (npc: Npc, user: User, quest: Quest) -> ()

local function offer(npc: Npc, _user: User, quest: Quest)
	questTalk.offer(npc, quest, sideOf(quest.id, false), refusal, atNpc)
end

local function finish(npc: Npc, _user: User, quest: Quest)
	questTalk.complete(npc, quest, sideOf(quest.id, true), refusal, atNpc)
end

-- Start and end at one NPC, or the 32517 hand-off to Ione
local function offerThenFinish(npc: Npc, user: User, quest: Quest)
	if not questTalk.offer(npc, quest, sideOf(quest.id, false), refusal, atNpc) then
		return
	end
	local ender = as(npc, endNpc[quest.id])
	if quest:canComplete(ender.id) then
		finish(ender, user, quest)
	end
end

local function warpToKritias(user: User)
	user:warp(kritias.field.southwesternBarracks)
end

-- 32490 at Neinheart or its bulb (q32490s): the start, then the way to Kritias
local function offerSuddenKingdom(npc: Npc, user: User, quest: Quest)
	if questTalk.offer(npc, quest, sideOf(quest.id, false), refusal, atNpc) then
		warpToKritias(user)
	end
end

-- 32490 under way: Neinheart sends the player again
local function resendSuddenKingdom(npc: Npc, user: User, _quest: Quest): boolean
	if not npc:askYesNo("Have you not reached Kritias yet? Shall I have you sent to its southwestern outskirts now?") then
		npc:sayOk("Make haste, then. Kritias lies beyond Leafre's Sky Nest.")
		return true
	end
	warpToKritias(user)
	return true
end

-- Gives back the start gifts of a running quest the player no longer holds
local function giveBack(npc: Npc, user: User, gifts: { number }, line: Page): boolean
	local missing: { [number]: number } = {}
	local any = false
	for _, id in gifts do
		if not user:hasItem(id) then
			missing[id] = 1
			any = true
		end
	end
	if not any then
		return false
	end
	if not user:canExchange(missing) then
		questTalk.close(npc, makeRoom)
		return true
	end
	user:exchange(missing)
	questTalk.close(npc, line)
	return true
end

-- 32494 (q32494s): the act gives nothing, so Blundell hands over the Blue Metal
local function offerGeneralsPet(npc: Npc, user: User, quest: Quest)
	local side = talk[q.generalsPet].start :: Side
	local hasMetal = user:hasItem(items.blueMetal)
	if not hasMetal and not user:canHold(items.blueMetal) then
		questTalk.close(npc, makeRoom)
		return
	end
	local pages = side.pages
	questTalk.lead(npc, table.move(pages, 1, #pages - 1, 1, {}))
	if not npc:askAccept(pages[#pages] :: string) then
		questTalk.close(npc, side.no or notNow)
		return
	end
	if not quest:start(npc.id) then
		questTalk.close(npc, notNow)
		return
	end
	if not hasMetal then
		user:gainItem(items.blueMetal, 1)
	end
	questTalk.speak(npc, side.yes or {})
end

local function giveBackBlueMetal(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.blueMetal }, "Lost the Blue Metal, buddy? Here's another chunk. Take it to #bBeatrice#k at the academy.")
end

local function giveBackCharger(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.charger }, "You lost the #b#t2432002##k I gave you? Be more careful, butterfingers!")
end

local function giveBackKritiasHistory(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.kritiasHistory, items.townHallOrb, items.ereveOrb }, "Misplaced the record? Fortunately, I keep copies of my copies. Do try to hold on to this one.")
end

local function giveBackMapleWorldHistory(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.mapleWorldHistory }, "You lost the book? Take this copy, and deliver it to the clerk in Kritias.")
end

local function giveBackPalaceDishes(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.palaceDishes }, "You lost the cookbook already? Fine, take it. I have it memorized by now anyway.")
end

local function giveBackWaterVase(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.waterVase }, "Spilled it already? Here's another vase. Save the water for Bernhardt this time.")
end

local function giveBackSpellbook(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.enchantedSpellbook }, "You lost the spellbook? Luckily I had another. Please take it to #bBeatrice#k.")
end

local function giveBackReportOrb(npc: Npc, user: User, _quest: Quest): boolean
	return giveBack(npc, user, { items.reportOrb }, "Here, another #bMagic Orb#k. It will take you straight to Ereve.")
end

-- Quest record of 32509: one digit per woman, in the demand summary's order
local kRevealDigits = "0000"
local kRevealed = "1111"

type Reveal = {
	digit: number,
	lines: { Page },
	again: Page,
}

local reveals: { [number]: Reveal } = {
	[n.parma] = {
		digit = 1,
		lines = {
			"You again? What could you POSSIBLY want now?",
			me("Are you... the real princess?"),
			"M-me? The princess?! Don't be absurd! I've served the royal family since before you were born!",
		},
		again = "I am NOT the princess. Now shoo!",
	},
	[n.beatrice] = {
		digit = 2,
		lines = {
			"Oh, #h0#! Back for more magical consultation?",
			me("Are you secretly the princess of Kritias?"),
			"Me? A princess? My only crown is a thinking cap, and it's woven from pure academi-thread.",
		},
		again = "Still no tiara on this head, I'm afraid.",
	},
	[n.bianca] = {
		digit = 3,
		lines = {
			"What do you want now?",
			me("Are you the princess?"),
			"Do I LOOK like I'd wear a frilly dress and wave at peasants? Get lost before I set your eyebrows on fire.",
		},
		again = "I told you already. Not a princess. Beat it.",
	},
	[n.nitaRevealing] = {
		digit = 4,
		lines = {
			"Weapons? Armors? Take a look at what I've got!",
			me("Actually, I wanted to ask... are you the princess?"),
			"Me? This is pop's shop. I'm just keeping an eye on things. If I were a princess, would I be haggling over sword prices?",
		},
		again = "Still just keeping an eye on pop's shop. Need a sword?",
	},
}

-- A started 32509 record is never reset
function kritias.beginRevealing(user: User): boolean
	local quest = user:quest(q.revealingRoyalty)
	if quest.state == kStarted then
		return true
	end
	if quest.state ~= kNotStarted or not quest:start() then
		return false
	end
	quest:setRecord(kRevealDigits)
	user:progressMessage("Talk to Parma, Beatrice, Bianca and Nita to find the real princess.")
	return true
end

local function revealRecord(quest: Quest): string
	local record = quest.record
	if #record ~= #kRevealDigits or string.match(record, "^[01]+$") == nil then
		return kRevealDigits
	end
	return record
end

-- One 32509 digit per woman: Parma, Beatrice, Bianca, Nita
local function revealTalk(npc: Npc, user: User): boolean
	local reveal = reveals[npc.id]
	if reveal == nil or user:questState(q.royalDecoy) ~= kCompleted then
		return false
	end
	if not kritias.beginRevealing(user) then
		return false
	end
	local quest = user:quest(q.revealingRoyalty)
	if quest.state ~= kStarted then
		return false
	end
	local record = revealRecord(quest)
	local digit = reveal.digit
	if string.sub(record, digit, digit) == "1" then
		questTalk.close(npc, reveal.again)
		return true
	end
	local lines = reveal.lines
	questTalk.lead(npc, table.move(lines, 1, #lines - 1, 1, {}))
	local updated = string.sub(record, 1, digit - 1) .. "1" .. string.sub(record, digit + 1)
	quest:setRecord(updated)
	if updated == kRevealed then
		user:progressMessage("You have talked to every woman in Kritias. Complete Revealing Royalty from the quest window.")
	end
	questTalk.close(npc, lines[#lines])
	return true
end

local function finishRoyalDecoy(npc: Npc, user: User, quest: Quest)
	if questTalk.complete(npc, quest, sideOf(quest.id, true), refusal, atNpc) then
		kritias.beginRevealing(user)
	end
end

-- 32508 at Miriam: the decoy's confession, the completion, then 32509 at once
local function royalDecoy(npc: Npc, user: User, quest: Quest)
	if questTalk.offer(npc, quest, sideOf(quest.id, false), refusal, atNpc) and quest:canComplete(npc.id) then
		finishRoyalDecoy(npc, user, quest)
	end
end

-- 32508 done but 32509 never started (the self start came during a talk)
local function resumeRevealing(npc: Npc, user: User, _quest: Quest): boolean
	if user:questState(q.revealingRoyalty) ~= kNotStarted or not kritias.beginRevealing(user) then
		return false
	end
	questTalk.close(npc, "Parma's watching... Go on, talk to the other ladies around town. Maybe one of them knows something!")
	return true
end

export type Step = {
	quest: number,
	start: Handler?,
	finish: Handler?,
	-- While started and not completable here, true once it spoke
	started: ((npc: Npc, user: User, quest: Quest) -> boolean)?,
	-- While completed, a recovery that is true once it spoke
	completed: ((npc: Npc, user: User, quest: Quest) -> boolean)?,
}

local function runSteps(npc: Npc, user: User, list: { Step }): boolean
	for _, step in list do
		local quest = user:quest(step.quest)
		local state = quest.state
		local start = step.start
		if state == kNotStarted and start ~= nil then
			local speaker = as(npc, startNpc[step.quest])
			if quest:canStart(speaker.id) then
				start(speaker, user, quest)
				return true
			end
		end
		local finishStep = step.finish
		if state == kStarted and finishStep ~= nil then
			local speaker = as(npc, endNpc[step.quest])
			if quest:canComplete(speaker.id) then
				finishStep(speaker, user, quest)
				return true
			end
		end
	end
	for _, step in list do
		local quest = user:quest(step.quest)
		local state = quest.state
		local completed = step.completed
		if state == kCompleted and completed ~= nil and completed(npc, user, quest) then
			return true
		end
		if state == kStarted then
			local started = step.started
			if started ~= nil and started(npc, user, quest) then
				return true
			end
			local entry = talk[step.quest]
			local line: Page? = nil
			if entry ~= nil then
				line = if step.finish ~= nil then entry.waiting else entry.reminder
			end
			if line ~= nil then
				questTalk.close(npc, line)
				return true
			end
		end
	end
	return false
end

-- The NPC steps by template id: what each one starts, ends or gives back
local steps: { [number]: { Step } } = {
	[n.soldier] = {
		{ quest = q.suddenKingdom, finish = finish },
	},
	[n.isaac] = {
		{ quest = q.passingMuster, start = offer, finish = finish },
		{ quest = q.costOfEntry, start = offer, finish = finish },
		{ quest = q.upTheLadder, start = offer },
	},
	[n.blundell] = {
		{ quest = q.upTheLadder, finish = finish },
		{ quest = q.generalsPet, start = offerGeneralsPet, started = giveBackBlueMetal },
	},
	[n.beatrice] = {
		{ quest = q.generalsPet, finish = finish },
		{ quest = q.magicProfessor, start = offer },
		{ quest = q.crackingTheCode, finish = finish },
		{ quest = q.spellBreaking, start = offer, finish = finish },
		{ quest = q.absentPentacle, start = offer, finish = finish },
		{ quest = q.questionOfScale, start = offer, started = giveBackReportOrb },
	},
	[n.chen] = {
		{ quest = q.magicProfessor, finish = finish },
		{ quest = q.paranoidSchoolboy, start = offer, finish = finish },
		{ quest = q.allHisFault, start = offer },
	},
	[n.bianca] = {
		{ quest = q.allHisFault, finish = finish },
		{ quest = q.bloodthirstySchoolgirl, start = offer, finish = finish, started = giveBackCharger },
		{ quest = q.theClerk, start = offer },
	},
	[n.hirrel] = {
		{ quest = q.theClerk, finish = finish },
		{ quest = q.missingHistory, start = offer, started = giveBackKritiasHistory },
		{ quest = q.gapInTime, finish = finish },
		{ quest = q.audience, start = offer },
		{ quest = q.royalCook, finish = finish },
		{ quest = q.hungryForWords, start = offer, finish = finish },
		{ quest = q.feedingTime, start = offer, started = giveBackPalaceDishes },
		{ quest = q.invasionInvestigation, finish = finish },
		{ quest = q.crackingTheCode, start = offer, started = giveBackSpellbook },
	},
	[n.miriam] = {
		{ quest = q.audience, finish = finish },
		{ quest = q.requestOfAPrincess, start = offer, finish = finish },
		{ quest = q.royalDecoy, start = royalDecoy, finish = finishRoyalDecoy, completed = resumeRevealing },
	},
	[n.parma] = {
		{ quest = q.implacableMaid, start = offer, finish = finish },
		{ quest = q.irrepressibleMaid, start = offer, finish = finish },
		{ quest = q.unbearableMaid, start = offer },
		{ quest = q.servingBoy, finish = finish },
	},
	[n.ianInn] = {
		{ quest = q.unbearableMaid, finish = finish },
		{ quest = q.servingBoy, start = offer },
	},
	[n.michelin] = {
		{ quest = q.royalCook, start = offer },
		{ quest = q.feedingTime, finish = finish },
		{ quest = q.undercover, start = offer },
	},
	[n.bernhardt] = {
		{ quest = q.undercover, finish = finish },
		{ quest = q.trustMe, start = offer, finish = finish },
		{ quest = q.hintFromTheMask, finish = finish },
		-- The Ian twin shows only once the client applies 32516's condition
		{ quest = q.realPrincess, start = offerThenFinish },
	},
	[n.cantor] = {
		{ quest = q.behindTheMask, start = offerThenFinish, finish = finish },
		{ quest = q.hintFromTheMask, start = offer, started = giveBackWaterVase },
	},
	[n.ianMarket] = {
		{ quest = q.realPrincess, start = offerThenFinish },
	},
	[n.ione] = {
		{ quest = q.realPrincess, finish = finish },
		{ quest = q.fallenCastle, start = offerThenFinish, finish = finish },
		{ quest = q.invasionInvestigation, start = offer },
	},
}

local neinheartSteps: { Step } = {
	{ quest = q.suddenKingdom, started = resendSuddenKingdom },
	{ quest = q.missingHistory, finish = finish },
	{ quest = q.gapInTime, start = offer, started = giveBackMapleWorldHistory },
	{ quest = q.questionOfScale, finish = finish },
	{ quest = q.beforeTheStorm, start = offerThenFinish, finish = finish },
}

local neinheartOfferSteps: { Step } = {
	{ quest = q.suddenKingdom, start = offerSuddenKingdom },
}

-- String.wz d0 / n0 lines for a click with nothing to do
local idle: { [number]: string } = {
	[n.isaac] = "You cause trouble here, you gotta answer to me.",
	[n.blundell] = "I'm General Blundell, but you can call me Ol' Blundy.",
	[n.hirrel] = "With the library closed, there's nothing to do but count the seconds.",
	[n.chen] = "The academy's one thing, but did they have to close the cafeteria, too?",
	[n.bianca] = "A spell's good, but so's a fist to the nose.",
	[n.beatrice] = "It's hard to run an academy when you're the only teacher left.",
	[n.miriam] = "Y-yes, I am thine princess...eth.",
	[n.parma] = "Her Highness is much, MUCH too exhausted to see any visitors.",
	[n.cantor] = "A kingdom shrouded in darkness... A castle in the sky... This will make a killer song!",
	[n.michelin] = "I'm the kingdom's--no, the world's fanciest chef!",
	[n.bernhardt] = "I'm on a mission. Er, a walk. I'm on a walk.",
	[n.ianInn] = "I am a serving boy.",
	[n.ione] = "My responsibility is to my people.",
	[n.parmaMarket] = "We lost His Majesty. We won't lose his daughter, too.",
	[n.cantorMarket] = "That was most amusing. Good show!",
	[n.michelinMarket] = "For a second, I thought the Black Mage himself was here!",
	[n.ianMarket] = "Bernhardt, are you okay?",
	[n.nitaRevealing] = "This is pop's shop. I'm just keeping an eye on things.",
	[n.soldier] = "All clear!",
}

-- A story NPC clicked: the 32509 talk, then its steps, then its idle line
function kritias.npcTalk(npc: Npc, user: User)
	if revealTalk(npc, user) then
		return
	end
	local list = steps[npc.id]
	if list ~= nil and runSteps(npc, user, list) then
		return
	end
	npc:sayOk(idle[npc.id] or "...")
end

-- Neinheart (tutorNineheart): false when no running Kritias step applies
function kritias.neinheart(npc: Npc, user: User): boolean
	if npc.id ~= n.neinheart then
		return false
	end
	return runSteps(npc, user, neinheartSteps)
end

-- Runs after the Cygnus Knights' advancements, which a fresh offer must not hide
type Return = { choice: string, field: number }

-- Public fields, mapped to the player's family by kritias.travelField
local neinheartReturns: { Return } = {
	{ choice = "Send me to the Kritias Town Hall.", field = 241000120 },
	{ choice = "Send me to the Northern Barracks.", field = 241000200 },
}

-- The report orbs only lead to Ereve, so Neinheart sends a player back
local function offerReturn(npc: Npc, user: User): boolean
	local targets: { number } = {}
	local choices: { string } = {}
	for _, row in neinheartReturns do
		local target = kritias.travelField(user, row.field)
		if target ~= nil then
			table.insert(targets, target)
			table.insert(choices, row.choice)
		end
	end
	if #targets == 0 then
		return false
	end
	table.insert(choices, "Nothing, thank you.")
	local choice = npc:askMenu("Kritias still needs every hand it can get. Shall I send you back?", choices) + 1
	local target = targets[choice]
	if target ~= nil then
		user:warp(target)
	end
	return true
end

function kritias.neinheartOffer(npc: Npc, user: User): boolean
	if npc.id ~= n.neinheart then
		return false
	end
	return runSteps(npc, user, neinheartOfferSteps) or offerReturn(npc, user)
end

-- The startscript and endscript of Check.img (q32490s ... q32516e)
local startScripts: { [number]: Handler } = {
	[q.suddenKingdom] = offerSuddenKingdom,
	[q.generalsPet] = offerGeneralsPet,
	[q.magicProfessor] = offer,
}

local endScripts: { [number]: Handler } = {
	[q.costOfEntry] = finish,
	[q.audience] = finish,
	[q.hintFromTheMask] = finish,
}

function kritias.startScript(npc: Npc, user: User, quest: Quest)
	local handler = startScripts[quest.id]
	if handler == nil then
		error(`quest {quest.id} has no Kritias start script`)
	end
	if quest.state ~= kNotStarted then
		return
	end
	handler(as(npc, startNpc[quest.id]), user, quest)
end

function kritias.endScript(npc: Npc, user: User, quest: Quest)
	local handler = endScripts[quest.id]
	if handler == nil then
		error(`quest {quest.id} has no Kritias end script`)
	end
	if quest.state ~= kStarted then
		return
	end
	handler(as(npc, endNpc[quest.id]), user, quest)
end

-- consume_2432002: the charger shows the 32498 count and is never used up
function kritias.checkCharger(user: User)
	local quest = user:quest(q.bloodthirstySchoolgirl)
	if quest.state ~= kStarted then
		user:message("The Anti-magic Container is quiet. There is nothing to collect right now.")
		return
	end
	local count = tonumber(string.sub(quest.record, 1, kMobCountDigits)) or 0
	user:staticScreenMessage(`Anti-magic collected: {count} / {kritias.antiMagicGoal}`)
end

-- The public twin of a story field once 32524 is complete
function kritias.familyField(user: User, storyField: number): number
	if user:questState(q.beforeTheStorm) == kCompleted then
		return storyField - kPublicFamilyOffset
	end
	return storyField
end

local kFirstPublicField = 241000000
local kLastPublicField = 241009999
-- Below the barracks lie the town and Kingdom Road, behind Isaac's gate
local kFirstOutskirtsField = 241000200

-- Where a direct trip to a public Kritias field lands, nil while the story keeps the player out
function kritias.travelField(user: User, publicField: number): number?
	if publicField < kFirstPublicField or publicField > kLastPublicField then
		return publicField
	end
	if user:questState(q.beforeTheStorm) == kCompleted then
		return publicField
	end
	if user:questState(q.suddenKingdom) == kNotStarted then
		return nil
	end
	if publicField < kFirstOutskirtsField and user:questState(q.costOfEntry) ~= kCompleted then
		return nil
	end
	return publicField + kPublicFamilyOffset
end

-- minar_kritias in Sky Nest I (240010700): Freezing Forest 2 west00
function kritias.enterFromLeafre(user: User, portal: Portal)
	if user:questState(q.suddenKingdom) == kNotStarted then
		user:message("A strange force pushes you back. Neinheart in Ereve may know more about what lies beyond.")
		portal:refuse()
		return
	end
	user:warp(kritias.familyField(user, kritias.field.freezingForest2), "west00")
end

type Gate = { field: number, portal: string }

-- into_Kritias leads where the public twin's center00 portal does
local townGates: { [number]: Gate } = {
	[241020200] = { field = 241020100, portal = "center00" },
	[241020210] = { field = 241020110, portal = "east00" },
	[241020220] = { field = 241020120, portal = "west00" },
}

-- Isaac keeps strangers out of town until 32492 is complete
function kritias.enterTown(user: User, portal: Portal)
	local gate = townGates[user.fieldId]
	if gate == nil then
		portal:refuse()
		return
	end
	if user:questState(q.costOfEntry) ~= kCompleted then
		user:message("A soldier blocks the way. \"Isaac says no strangers get into Kritias!\"")
		portal:refuse()
		return
	end
	user:warp(kritias.familyField(user, gate.field), gate.portal)
end

return kritias
