--!strict
-- The Mihile story 20770-20805, from Ereve to Perion and Henesys
local mihile = require("lib/mihile")

local story = {}

story.field = {
	drillHallEntrance = 130020000,
	recruitGrounds1 = 913070300,
	recruitGrounds2 = 913070310,
	recruitGrounds3 = 913070320,
	hornyMushroomPen = 913070330,
	blueRibbonPigPen = 913070340,
	perion = 102000000,
	southernRidge = 102010000,
	assailantTent = 913070400,
	boogieTent = 913070410,
	-- The Victoria Bound ship, whose out00 lands at the Station to Ereve
	victoriaBound = 200090031,
}

story.event = {
	recruit = "mihile_recruit",
	tent = "mihile_tent",
}

-- The copies mihile_recruit holds, the entry first
story.recruitFields = {
	story.field.recruitGrounds1,
	story.field.recruitGrounds2,
	story.field.recruitGrounds3,
	story.field.hornyMushroomPen,
	story.field.blueRibbonPigPen,
}

-- The copies mihile_tent holds, the entry first
story.tentFields = {
	story.field.boogieTent,
	story.field.assailantTent,
}

story.npc = {
	tenBoogies = 1103004,
	winston = 1022006,
	assailant = 1106007,
	wornTent = 1106008,
	irena = 1106009,
	roca = 1103001,
}

story.quest = {
	cluesToPerion = 20779,
	forgottenTent = 20783,
	suspiciousMovement = 20784,
	truthSoCruel = 20785,
	slowerThanWind = 20796,
}

-- Quest.wz Check 20783 completes on this QR value
local kTentFound = "Discovery"

local assailantMob = 9001056
-- Quest.wz Check 20784 asks for 16 Unidentified Assailants
local kAssailantsPerSpot = 4
-- Jr. Boogie spots of 913070410 on the tent's ledge, 4 assailants each
local assailantSpots = {
	{ x = -14, y = 1607 },
	{ x = 186, y = 1585 },
	{ x = 458, y = 1590 },
	{ x = 721, y = 1552 },
}

local rareFireFlower = 4033227
-- Quest.wz Check 20796 asks for 3 Rare Fire Flowers
local kFireFlowersNeeded = 3

-- Recruit Training Grounds 1-3, entered from 130020000 in00
local trainingGrounds = {
	{ quest = 20771, field = story.field.recruitGrounds1 },
	{ quest = 20772, field = story.field.recruitGrounds2 },
	{ quest = 20773, field = story.field.recruitGrounds3 },
}

-- The Monster Pens, entered from 130020000 mob00
local monsterPens = {
	{ quest = 20774, field = story.field.hornyMushroomPen },
	{ quest = 20775, field = story.field.hornyMushroomPen },
	{ quest = 20776, field = story.field.blueRibbonPigPen },
}

local kRoomText = "Make some room in your inventory and talk to me again."

type Dialog = { playerSpeaks: boolean? }

type Side = {
	pages: { string },
	yes: { string }?,
	no: string?,
	player: boolean?,
}

type Talk = {
	start: Side?,
	finish: Side?,
	waiting: string?,
}

-- Quest.wz Say pages of the story, as the quest window would show them
local talk: { [number]: Talk } = {
	[20770] = {
		start = {
			pages = {
				"Enjoying your new life here in Ereve, Mihile? I know you are not used to it, but I believe the name suits you. \nEveryone in Ereve has chosen to fight for Cygnus. It's time you made that choice as well. \r\n#L0##bI don't know, it seems like a lot of hassle.#l\n#k",
				"Oh, I assure you that it will be. Go register to be a trainee knight. #b#eKiku#k#n the Training Instructor will be expecting you on the double.",
			},
			yes = {
				"Kiku is in #bTraining Forest 1#k. Take a left and you will run into him. Or you could use your World Map with [W] if you're impatient. \nBefore you go, I must tell you that Kiku is not human. He's of the Piyo Tribe. Try to refrain from attacking him, will you? He's sent a number of overexcited troops to the medics already.",
			},
			no = "Why do you look as if I've just eaten your favorite cat? You're not shy about meeting new people, are you?",
		},
		finish = {
			pages = {
				"You must be Mihile. Neinheart said you were coming over. Here's your paperwork.\r\n#L0##bUh, yeah. I'm ready to learn.\n  (It SPEAKS like a human...)#l\n#k",
				"Another bumpkin shocked to see a Piyo, huh? Well get your looks in now, cadet. \nYou aren't going to have time to gawk once the training starts.",
			},
			yes = {
				"Pull yourself together, recruit!",
			},
		},
		waiting = "Kiku is in #bTraining Forest 1#k. Take a left and you will run into him. Or you could use your World Map with [W] if you're impatient. \nBefore you go, I must tell you that Kiku is not human. He's of the Piyo Tribe. Try to refrain from attacking him, will you? He's sent a number of overexcited troops to the medics already.",
	},
	[20771] = {
		start = {
			pages = {
				"I need to get a bead on your fitness level. Run to the #bEntrance to the Drill Hall#k west of here and hustle into the Elf Elementary. I want you to take down #b#e20 Green Mushrooms#k#n on the double and then meet back me at the Entrance to the Drill Hall. You got all that?",
			},
			yes = {
				"Follow the road and keep going west!",
			},
			no = "Don't get your pretty locks in a tussle. I won't get you killed.",
		},
		finish = {
			pages = {
				"You barely broke a sweat on that. I'll have to run you a little harder next time. ",
			},
			yes = {
				"I'm still working on the schedule. Come back later.",
			},
		},
		waiting = " Run to the #bEntrance to the Drill Hall#k west of here and hustle into the Elf Elementary. I want you to take down #b#e20 Green Mushrooms#k#n on the double and then meet back me at the Entrance to the Drill Hall. You got all that?",
	},
	[20772] = {
		start = {
			pages = {
				"Let's see what you've got, recruit. I'm jumping you up to flying monsters. Most recruits have a hard time adjusting to airborne foes. I'd like to see how you handle a pack of angry Stirges.",
			},
			yes = {
				"The Trained Attack Stirges don't fly too far, but they can be a real bear to get a lock on. Go to #bRecruit Training Grounds 2#k and take out #e#b30 Trained Attack Stirges#n#k.",
			},
			no = "Don't just rush into it, you blockhead. Think before you act!",
		},
		finish = {
			pages = {
				"You did okay. Take a breather before we move on.",
			},
			yes = {
				"I'm still working on the schedule. Come back later.",
			},
		},
		waiting = "The Trained Attack Stirges don't fly too far, but they can be a real bear to get a lock on. Go to #bRecruit Training Grounds 2#k and take out #e#b30 Trained Attack Stirges#n#k.",
	},
	[20773] = {
		start = {
			pages = {
				"It's time to get on to the real deal. There's a bunch of real Strange Pigs at #bRecruit Training Grounds 3#k that you need to deal with. Watch out, things could get weird out there. ",
			},
			yes = {
				"Go to #bRecruit Training Grounds 3#k and take down #e#b40 Strange Pigs#k#n. It'll build character, I swear. ",
			},
			no = "You're almost there, recruit. Suck it up and muscle through!",
		},
		finish = {
			pages = {
				"Good timing, cadet. There's an emergency going on.",
			},
			yes = {
				"I need to deal with some other recruits first. Talk to me in a minute!",
			},
		},
		waiting = "Go to #bRecruit Training Grounds 3#k and take down #e#b40 Strange Pigs#k#n. It'll build character, I swear. ",
	},
	[20774] = {
		start = {
			pages = {
				"Bad news! The Ereve Archives got ransacked by a bunch of monsters that got out of their pens. Everybody's pitching in to get the place back together. That means you need to help too.",
			},
			yes = {
				"Use the portal to the left to enter the Monster Pens. You need to get back #b10 #e#t4033197##k#n from the monsters.",
			},
			no = "You can't be selfish and be of any use to Ereve.",
		},
		finish = {
			pages = {
				"The Archives should be back in order in a couple of days. I don't envy the poor saps that have to refile everything though. Thanks for pitching in, kid.",
			},
			yes = {
				"You really are Chromile's kid, aren't you?",
			},
		},
		waiting = "Use the portal to the left to enter the Monster Pens. You need to get back #b10 #e#t4033197##k#n from the monsters.",
	},
	[20775] = {
		start = {
			pages = {
				"We're in some hot water, cadet! Some really important documents are still missing and Neinheart is on a rampage. You gotta help out again.",
			},
			yes = {
				"Go to the pen and find #b5 #e#t4033198##k#n papers before Neinheart comes down here and skins me!",
			},
			no = "We need to hurry on this!",
		},
		finish = {
			pages = {
				"Whew, thanks cadet. Neinheart just blew past here with a seriously mean look in his eyes.",
			},
			yes = {
				"I hope this is the end of this mess.",
			},
		},
		waiting = "Go to the pen and find #b5 #e#t4033198##k#n papers before Neinheart comes down here and skins me!",
	},
	[20776] = {
		start = {
			pages = {
				"Psst! Get over here a sec!",
				"Look, whatever you brought last time wasn't what Neinheart was looking for. You gotta go back in there and find #b5 of those #e#t4033218##k#n papers. I think the Blue Ribbon Pigs are the ones you should shake down...",
			},
			yes = {
				"We need to move on this before anyone else finds out.",
			},
			no = "Argh! Not so loud.",
		},
		finish = {
			player = true,
			pages = {
				"#b(What could be on this thing to have Neinheart so stirred up?)",
			},
			yes = {
				"What is this? \r\n#b'Knight Chromile, whereabouts unknown.\nLast known location thought to be Perion, but more investigation required. Information unreliable'\r\n#kNeinheart is looking for my real father?",
			},
		},
		waiting = "It must be in with the monsters in the other pen. I really think it was one of those sneaky Blue Ribbon Pigs. Go to the pen and recover #b5 #e#t4033218##k#n papers.",
	},
	[20777] = {
		start = {
			pages = {
				"Did you find it? Tell me you found it. \r\n#L0##b(I'd rather hold on to it for now) Sorry, but no. I didn't see anything. Maybe the monsters ate it... #l\n#k",
				"That was not what I wanted to hear. Neinheart's going to drop this on my lap for not managing the monster pens better...",
			},
			yes = {
				"I get it. I get it. Get away from me while you can.",
			},
			no = "What should I do? What CAN I do?  Arrgghh...",
		},
	},
	[20778] = {
		start = {
			player = true,
			pages = {
				"Is Neinheart looking for my father without telling me? Maybe they were looking before I came here. Either way, he should have told me!",
				"I have to go talk to him about it right now.",
			},
			no = "Wait, I need to think this through. If I ask Neinheart, he'll know I saw the document.",
		},
		finish = {
			pages = {
				"Mihile, so good to see you. Kiku tells me you were instrumental of the clean-up after the rather unfortunate mess that was the monster pen debacle. \r\n#L0##bI'm gonna be straight with you, Neinheart. I saw the documents you were looking for. I know you're looking for my father and I want to know why you didn't tell me.#l\n#k",
				"You have all the grace of a charging bull, don't you? Yes, I'm looking for your father. Or more specifically, I was looking for YOU. Do you have a problem with that? Would you rather I left you to waste away under the watchful gaze of a vitriolic fossil?\r\n#L0##bDon't try to dodge my question with big words. Why didn't you tell me?#l\n#k",
				"Because, my simple store clerk, I thought you might actually begin ENJOYING your life here in Ereve. Your father is nothing but a spark in the back of your mind that will burn down the life you are attempting to build. \r\n#L0##bI don't like you deciding what's best for me. I don't... I don't even know if he IS my father. I don't remember anything about him... #l\n#k",
				"You are a fool if you think you are not Chromile's child. I was uncertain myself, until the Empress set eyes on you. But you must understand that it is my JOB to make decisions about what is best for people. It is what I do best.",
			},
			yes = {
				"I kept the information about your father to myself because I thought it would wound you. Now I see that it has, and that it will only fester until it is cleaned and treated properly. If you will occupy yourself for a short time, I will find a way to provide the treatment you've forced me to administer.",
			},
		},
	},
	[20779] = {
		start = {
			pages = {
				"I expect you'll want to go after him, but I hope you will heed this advice. Burdens like these will only serve to crush any future you may have. Deal with them, and do it swiftly. The world cannot afford to have knights who are so mired in their own selfish pursuits that they would ignore the needs of other. Go to Perion, find Chromile, and then return to your duties.",
			},
			yes = {
				"Let me introduce you to someone that can help you finish this as quickly as possible. When you get to Perion, look for a girl named #b10 Boogies#k. I know, it is a ridiculous codename, but one she insisted upon. She's still very green, but I am sure she will be able to aid you.",
				"I've made arrangements a boat to take you directly to Perion. It's waiting for you at the docks. Speak to #b#eKiriru at the Sky Ferry#n#k and you can be on your way.",
			},
			no = "Did you change your mind? Or are you afraid to deal with your past?",
		},
		finish = {
			pages = {
				"You have to be Chromile's kid! Welcome, so nice to meet you! They call me 10 Boogies for entirely classified reasons. ",
			},
			yes = {
				"I was told I should offer you some help, so that's what I'm gonna do!",
			},
		},
		waiting = "Aren't you the one that Neinheart sent? I'm confused...",
	},
	[20780] = {
		start = {
			pages = {
				"Except, well... I'm kinda in a bind myself. I mean, it's nothing a knight like myself can't HANDLE, but... \r\n#L0##bWhat is it?#l\n#k",
				"I lost the badge that shows I'm in league with the knights and I can't find it! I think it might've fallen off when I was taking down the Jr. Boogies around here. Do you think you could find it? I'm gonna be in a lot of hot water if that thing is really gone.",
			},
			yes = {
				"Awesome! #bJr. Boogies#k live just south of Perion. It's really close, promise!",
			},
			no = "Well, I'm not saying you have to help me but, well... it is how it is...",
		},
		finish = {
			pages = {
				"Oh my goodness, it's like watching somebody bring my LIFE back! Thank you! Thank you so much!",
			},
		},
		waiting = "#bJr. Boogies#k live south of Perion. It's not really far.",
	},
	[20781] = {
		start = {
			pages = {
				"So, what do you need? Ask me anything! \r\n#L0##bTell me what you know about Chromile. Neinheart said you saw him in Perion and I'm trying to find him.#l\n#k",
				"Oh, yeah! I sent that info over a while back. A lot of stories seem to point to Perion as his birthplace, but I couldn't confirm it. I met a scholar over at Boulder Mountain that said he knew Chromile; even said he'd seen him around Perion recently! I tried to get some more info out of him, but that old coot had a temper like a Horny Mushroom! \r\n#L0##bWho did you talk to?#l\n#k",
				"There's a really mean old archaeologist named Winston that hangs around here. He claims to have the best memory in Maple World, but he's also got at least the second best temper I've ever seen. You might wanna go talk to him about it...",
			},
			yes = {
				"I usually see Winston yelling at passersby from a rock perch in the #b#eRugged Rocky Zone#k#n, up in the North Rocky Mountain. Follow the road north... you won't miss him. Nobody is that lucky.",
			},
			no = "Good choice, he's a real creep.",
		},
		finish = {
			pages = {
				"Who are you? Why are you stepping there? Get out of here! \r\n#L0##bOh, sorry. Are you Winston? You're just like old man Limbert... #l\n#k",
				"You show up at MY camp unannounced and compare me to a man I don't know?! I've killed men for less! Go away!",
			},
		},
		waiting = "I usually see Winston yelling at passersby from a rock perch in the #b#eRugged Rocky Zone#k#n, up in the North Rocky Mountain. Follow the road north... you won't miss him. Nobody is that lucky.",
	},
	[20782] = {
		start = {
			pages = {
				"You are determined to be a pain in my backside, aren't you? Spit it out, whelp. Every minute I speak with you endumbens me tenfold. Wait, endumbens isn't a word! See what you did?!\r\n#L0##bThey tell me you know everything that goes on in Perion. I was hoping they weren't lying.#l\n#k",
				"Well, THEY are right, whichever gossipy imbeciles you got your information from. I know everything that has ever happened and everything ever will happen in Perion! \r\n#L0##bThen you know who Chromile is...#l\n#k",
				"Of course I know him. He was the famous 'Knight of Light' everybody used to fawn over. All a bunch of pomp and flash, if you ask me. He showed everybody his true colors later on in life.\r\n#L0##bI've heard he spent a lot of time in Perion. Do you remember seeing him?#l\n#k",
				"My memory is better than any book or tome your clumsy melon could even comprehend! I remember. I even have a picture of him in one of my... MY ALBUMS! Where are they? Those hideous thieving Jr. Boogies have been in my tent again! You there, go get them back on the double!",
			},
			yes = {
				"You'll find those Jr. Boogies wandering around with their jaws dragging the floor. Destroy them. Destroy them for stealing my things and then take my album back!",
			},
			no = "Oh, now you're 'too busy' to return the favor?! Good for nothing little punk...",
		},
		finish = {
			pages = {
				"Yes, see? This is me and the oh-so-gallant Chromile. I was far handsomer than he, don't you think?\r\n#b(The picture is worn and faded. It's impossible to make out any real details.)\r\n#L0##bSo, do you know where he is?#l\n#k",
				"I've heard rumor that he tucked tail and went to Sleepywood. After his wife went into the ground, he wasn't worth a meso.",
			},
		},
		waiting = "There will be some Jr. Boogies wandering around with their jaws dragging on the floor. Destroy them. Destroy them for stealing my things and then take my album back!",
	},
	[20783] = {
		start = {
			pages = {
				"I say, you don't need to be snooping around Sleepywood, not unless you're really looking to get a few broken bones. Perhaps you'd be more suited to a place like Perion Southern Ridge. I know he spent a little time there before he meandered off in a self-destructive haze.",
			},
			yes = {
				"You'll find a way to his tent up on the Perion Southern Ridge. The area is pretty desolate, so take a good look around.",
			},
			no = "I thought you were all gung-ho for Chromile! Weren't you going to start his fan club? That's a thing you young people do, isn't it?",
		},
		finish = {
			player = true,
			pages = {
				"It's hard to believe he stayed in this torn up sack of rags. It looks like he left in a hurry, too. Winston seemed to think he was well-respected... Did mother's death lead him down this road? Is this the life he left me behind for?",
			},
		},
		waiting = "Don't even think about Sleepywood. You'll get eaten alive, and I mean that in the most literal way possible. If you must continue your little goose hunt, go to the Perion Southern Ridge. You'll probably find some scraps he left behind.",
	},
	[20785] = {
		start = {
			pages = {
				"Y-you're definitely not some chump to be taken lightly. You're Chromile's kid, aren't you?\r\n#L0##bWho are you?! What do you know about my father?!#l\n#k",
				"Hahaha, you don't remember, do you? You were just a little kid then. You don't even know what happened to her... \r\n#L0##bH-her?! You know what happened to my mother, don't you? What did you do?!#l\n#k",
				"We didn't do anything to your old mom that your dad couldn't have stopped. We told him we'd let her live if he came alone, but he turned and ran like the coward he is. Chromile's the one that killed his old lady... \r\n#L0##bLiar! You're just a dirty liar!#l\n#k",
				"Believe what you want. I was expecting a lot more out of you, kid. Everybody said Chromile's kid was strong, but now I see you're just a lot of bluster, like your dad. Good luck with your life, and try not to take it too hard that your dad let his wife die. I'm outta here! Hahahaha! \r\n#b(The Unidentified Assailant is dashing into the Ghost Stumps. Catch him!)",
			},
		},
		finish = {
			player = true,
			pages = {
				"Argh! I can't track him with all those monsters in the way! F-father! Is what he said true?! You were supposed to be a good person! You were supposed to be the Knight of Light!",
			},
		},
	},
	[20786] = {
		start = {
			player = true,
			pages = {
				"I feel like I'm sinking. I need to get back to Ereve, back to Neinheart. I need answers.",
			},
			no = "No... Will speaking with him really help?",
		},
		finish = {
			pages = {
				"You look like a drowned rat. Slightly better than I expected, to be honest... \r\n#L0##bWas my father... was Chromile a good person? Was he worth all of this?#l\n#k",
				"I see the trail through your father's past is as full of brambles as I had assumed. The truth, my young friend, is that I do not know and you may never truly know. However, I will tell you one thing... \nWhen you find yourself confronted with a truth that seems to bring you to your knees, open your eyes and look for the whole of the story. It is easy delude yourself with facts, believing you see the whole picture, but it is a conceit. There is always more to a story. Whether it be good or bad, it can at least be whole, and in that you can find peace.",
			},
		},
	},
	[20787] = {
		start = {
			pages = {
				"Mihile! You seem troubled.\r\n#L0##bI am haunted, Empress. The more I find out about my father, the more lost I feel...#l\n#k",
				"I have heard nothing but good tales of your fathers' bravery and loyalty. I didn't know him myself, but I would not discount the tales of those who had.\r\n#L0##bHow can anyone ever live up to those stories, highness? You searched for a knight of ultimate purity... but you only found me.#l\n#k",
				"I began the search for Chromile because of the stories, but I didn't expect any single man to live up to those tales. I only wanted a person I could trust, and that is exactly what I found. I found the Knight of Light, and I do not regret it.\r\n#L0##bEveryone keeps calling me that, but I don't see how you can be so sure. I don't remember anything about my childhood. What if I'm not the person you were trying to find?#l\n#k",
				"Sometimes we must trust in things we cannot see. I feel the power of light inside you, Mihile. Please believe in me, if nothing else.\r\n#L0##bI do, highness, but... won't I be devoured by the darkness like Chromile?#l\n#k",
				"Light and dark are part of a whole. Neither side should fear the other. Calm yourself and you will find the clarity you need to see past this crisis of faith.",
			},
			yes = {
				"I hope your sorrow and worries leave you soon.",
			},
			no = "I know times are difficult, but you must press on.",
		},
		finish = {
			player = true,
			pages = {
				"The Empress's words seem to have parted the clouds above my head. I think I can get back to my search.",
			},
		},
		waiting = "I hope your sorrow and worries leave you soon.",
	},
	[20788] = {
		start = {
			player = true,
			pages = {
				"Perion still has a few answers to give me. I shouldn't have gotten so riled up over the words of some heartless swine. I'll return to 10 Boogies and start my search anew.",
			},
			no = "Maybe I should spend a little time here first...",
		},
		finish = {
			pages = {
				"Glad to see you back! You looked so sad when you left last time. Maybe the new info that I found will cheer you up.",
			},
		},
	},
	[20789] = {
		start = {
			pages = {
				"I went out to that tent when you left for Ereve, and I saw Winston coming out. I think. It was dark, but with those glasses and the moustache, it had to be #e#bWinston#k#n. You should go talk to him.",
			},
			yes = {
				"It looked like Winston had something in his hands, but I don't know what it was.",
			},
			no = "Oh, I thought you'd be interested.",
		},
		finish = {
			pages = {
				"You again?! Be careful where you tromp around with those oversized boats you call feet! There are important artifacts in this area!.",
			},
		},
		waiting = "It looked like Winston had something in his hands, but I don't know what it was.",
	},
	[20790] = {
		start = {
			pages = {
				"I'm assuming you WANT something again? \r\n#L0##bYou took something out of the old tent on Gusty Peak. Those were my father's belongings. Give them to me.#l\n#k",
				"Your FATHER? Are you trying to tell me Chromile was your father? That is preposterous.\r\n#L0##bIt is the truth. Now give me back his things.#l\n#k",
				"Where's your proof? His diaries are full of great research. Chromile was a collector, like me. His diaries and research materials belong here! Now, I am not totally without heart... I will allow you to LOOK at his things. For a while. Not long. And wash your hands.",
			},
			yes = {
				"You've made the right decision. Unfortunately, I lied when I said the diary was here. A monster stole it from me three days ago. I believe it was one of the #b#eStumps#k#n, but I didn't actually see it happen. If you want to see that diary, 'investigate' 50 Stumps. I'm sure it will show up.",
			},
			no = "Is that it? You can't expect me to believe you're related to Chromile if you can't give me ANY proof. I'm a man of science!",
		},
		finish = {
			pages = {
				"Why are your hands as empty as your head? Where is the diary?\r\n#L0##bNone of the Stumps had it. It must have been another monster...#l\n#k",
				"Another monster? It could only be...",
			},
		},
		waiting = "You've made the right decision. Unfortunately, I lied when I said the diary was here. A monster stole it from me three days ago. I believe it was one of the #b#eStumps#k#n, but I didn't actually see it happen. If you want to see that diary, 'investigate' 50 Stumps. I'm sure it will show up.",
	},
	[20791] = {
		start = {
			pages = {
				"The Dark Stumps! You need to go teach those beasts a lesson about taking our things!",
			},
			yes = {
				"Go to #bDusty Wind Hill#k, beat up #b50 #eDark Stumps#n#k, and bring back that diary!",
			},
			no = "I thought you cared! Why don't you ever care?!",
		},
		finish = {
			pages = {
				"I told you it was the Dark Stumps! They'll steal just about anything, even without arms. All right, you can take a look now. Or, at least... wait... this thing is in shambles!",
			},
		},
		waiting = "Think they can make a fool out of Winston, do they?! Go beat down #b50 #eDark Stumps#n#k and bring back that diary!",
	},
	[20795] = {
		start = {
			pages = {
				"You look as if a burden has been lifted from your shoulders. I hope this will be the end of your moping around, because I have an assignment for you.",
				"Not long ago, a woman named Irena came to Ereve to pledge her service to Empress Cygnus. I was caught off guard by her looks, but her skills with the bow were rather impressive. ",
				"She told me she was traveling to Victoria Island for training. Find her, gain her trust. She will make a valuable ally. Begin your search at the #bSix Path Crossway#k.",
			},
			yes = {
				"You will recognize her the moment you see her. Archers always have... a way about them.",
			},
			no = "You would be unwise to ignore this woman.",
		},
		finish = {
			pages = {
				"You must be the knight. Neinheart and Kiku told me you were quite a soldier. Did you come all the way out here just to see me?\r\n#L0##bI, uh... I guess I did. Nice to meet you.#l\n#k",
				"And you. I find training in Ereve to be limited at best, so I came out to Victoria Island to get some real-world experience. There's a vast world of adventure out there just waiting for me! \r\n#L0##bYou're pretty... brave if you jumped straight to Victoria Island with no training. #l\n#k",
				"I look forward to working with you!",
			},
		},
		waiting = "You will recognize her the moment you see her. Archers always have... a way about them.",
	},
	[20796] = {
		start = {
			pages = {
				"Mihile, your eyes are shining like I've never seen. The time away has clearly been kind to you. I am afraid I've called you here for my own personal reasons.",
				"There is a flower that blooms in the Burnt Lands near Perion this time of year. It is called the Rare Fire Flower, and with it I can warm Ereve through the next winter. I was hoping to put you in charge of gathering them.",
			},
			yes = {
				"The flowers are very rare and wither quickly once they are cut. You can find them along the cliffs of the #bBig Rocky Road#k, #bRugged Rocky Zone#k, and #bGusty Peak#k.",
			},
			no = "I guess it's too difficult of a task.",
		},
		finish = {
			pages = {
				"Ah, I-I'm sorry, Mihile. I couldn't get word to you in time, but Irena brought me a Fire Flower earlier. She said that she had heard I wanted one, so she put aside her training to get it. I hope you don't feel bad. I'll take yours as well. With the two of them, we will have more than enough heat!",
			},
			yes = {
				"Thank you for giving your all, loyal knight...\r\n#b(What is Irena trying to pull here?)",
			},
		},
		waiting = "The flowers are very rare and wither quickly once they are cut. You can find them along the cliffs of the #bBig Rocky Road#k, #bRugged Rocky Zone#k, and #bGusty Peak#k.",
	},
	[20797] = {
		start = {
			pages = {
				"Are you still in Perion? I need you in Ellinia immediately. Our scout there has reported a great number of Eyes in the forest and then we lost contact. Get into the Ellinian forest and clear it out.",
			},
			yes = {
				"Go east from the Six Path Crossway to the forests of Ellinia. Eliminate 80 Evil Eyes.",
			},
			no = "This is not a request.",
		},
		finish = {
			pages = {
				"Mihile, are you at Ellinia? I guess you're a little late. Irena already resolved the issue. Though I'm sure the locals will be happy that you trimmed the monster population.",
			},
			yes = {
				"I'll contact you next time you're of use.\r\n#b(Irena keeps beating you to the punch. At this rate, you'll be out of work...)",
			},
		},
		waiting = "Go east from the Six Path Crossway to the forests of Ellinia. Eliminate 80 Evil Eyes.",
	},
	[20798] = {
		start = {
			pages = {
				"Hello there! I believe this is the first time we've met, isn't it? I don't know, I've been told I have the memory of a goldfish. The name's Roca and I'm a scout from Ereve. I called you because the golems are going crazy over at the Golem's Temple south of Henesys. I need somebody to go clear out the Mixed Golems before they tear the place down!",
			},
			yes = {
				"Oh, by the way, some of the golems are mutants, but they look the same as the regular Mixed Golems. You're going to have to smash about 50 just to be sure you got the bad ones.",
			},
			no = "Are you sure? Wait, who are you?",
		},
		finish = {
			pages = {
				"Ah, Mihile. Did you go to the Golem's Temple?\r\n#L0##bYes, but I couldn't find any mutated Mixed Golems.#l\n#k",
				"What? I don't remember that. I sent a lady named Arena or Iringo or something to take care of the golems. Were you out there too? That's kind of mean, just beating up on innocent golems. You're mean!",
			},
			yes = {
				"Why do you look so angry? \r\n#bBecause there's a woman who keeps beating me to my own work and I think it's my own fault...#k",
			},
		},
		waiting = "Oh, by the way, some of the golems are mutants, but they look the same as the regular Mixed Golems. You're going to have to smash about 50 just to be sure you got the bad ones.",
	},
	[20799] = {
		start = {
			player = true,
			pages = {
				"I thought for sure I'd been giving my all. I slacked off on training while I was trying to find my father. I need to talk to Irena and find out what she has that I don't. That's the only way I can be a true knight.",
			},
			yes = {
				"Will Irena still be on the Six Path Crossway?",
			},
		},
		finish = {
			pages = {
				"Long time no see, knight! I thought for sure we'd run across one another sooner or later. \r\n#L0##bIrena, tell me what makes you so strong. I need to know.#l\n#k",
				"Well aren't you serious all of a sudden? Feeling a little jealous of little old me? Hehehe, relax, I'm just teasing. To tell you the truth, I'm not that skilled, I just work really hard. I've had a bow in my hand since I was a little girl. I didn't get good at shooting on accident, I've worked every day to be the best.\r\n#L0##bBut, don't you feel like you're already good enough?#l\n#k",
				"I'll never be good enough. There will always be a new challenge, a new stage for me to beat. I love what I do and I'll do it until the day my arms fall off. Don't you feel that way about the sword?",
			},
			yes = {
				"There's a northwesterly wind blowing. I need to go to Ellinia. I'll see you soon, knight of light. I hope you find your passion.",
			},
		},
	},
	[20800] = {
		start = {
			pages = {
				"Mihile, I need you in Perion. I've received word that one of Aria's lost treasures is there. Go to the #e#bGusty Peak#k#n on the North Rocky Mountain, near Perion, and battle the Ghost Stumps. One of them should lead you to the treasure.",
			},
			yes = {
				"This is a dangerous mission to take on by yourself. Take Irena with you.\r\n#b(I don't need her help. I don't need anyone's help. I have to do this on my own...)#k",
			},
			no = "Retrieving Aria's keepsake is of utmost importance. And I do not appreciate your back-talk.",
		},
		finish = {
			pages = {
				"I told you to take Irena, yet she tells me you didn't even contact her! How can you call yourself a knight when you ignore my orders?!\r\n#L0##bI defeated the monsters and retrieved Empress Aria's keepsake all on my own! I didn't need anyone to hold my hand!#l\n#k",
				"I will not permit that kind of reckless nonsense among my knights. When I give you an order, you execute it to the letter.\r\n#L0##bI-I was just trying to give my all! I wanted to show you I could do it... #l\n#k",
				"I do not need you to prove your strength in some errant playground squabble, Mihile. I need you to be a leader. And leaders do not act on their own behalf.",
			},
		},
		waiting = "This is a dangerous mission to take on by yourself. Take Irena with you.\r\n#b(I don't need her help. I don't need anyone's help. I have to do this on my own...)#k",
	},
	[20801] = {
		start = {
			player = true,
			pages = {
				"I've been too caught up trying to beat Irena to see the world around me. I only thought about beating her, but now I think I understand. It's okay to rely on people with great strength. Those are the people you can trust when times go bad. That's what you were missing, wasn't it father?",
				"I should speak with Irena. She would make a great ally.",
			},
			no = "It's going to be really awkward. Maybe I should get something to eat and think about it...",
		},
		finish = {
			pages = {
				"Hey, buddy! I heard about what you did in the swamp. Don't worry about that dressing-down you got from Neinheart. He was probably just cranky. \r\n#L0##bIrena, I need to be straight with you. I've been jealous of you. I saw your accomplishments and your skills as a threat to me. It wasn't fair, and I want to apologize. Can you forgive me?#l\n#k",
				"YOU were jealous of ME? Hahahaha! That's ridiculous! From the moment I set eyes on you, I though to myself 'now THIS is natural-born talent.' I've been doing everything I can just to keep up with you. I'm flattered that you would even have those thoughts for a split second.",
			},
			yes = {
				"Friends, okay? To the very end.",
			},
		},
	},
	[20802] = {
		start = {
			pages = {
				"Hey, I think Neinheart's lookin' for you. Better speed it up and get over there. Even the Black Mage wouldn't want to deal with Neinheart on a bad day.",
			},
			no = "I said Neinheart is looking for you! What part of HURRY UP did you not get?",
		},
		finish = {
			pages = {
				"It has been some time since the day we first met, hasn't it? You left your home and placed your trust in strangers. You are a brave young warrior.",
				"I don't believe I've explained properly, but Maple World was once under the rule of the Black Mage. Five heroes appeared and stopped his tyrannical reign, but at a high cost. Empress Aria lost her life.",
				"Lady Cygnus cannot share the same fate. That is why I formed the knights and that is why I do everything that I do. I'm telling you this because I believe you feel the same. We are on the same side, as we will always be, and I am certain that you are ready to stand at my side. Take some time and think about it, but be quick.",
			},
			yes = {
				"It's been a while...",
			},
		},
		waiting = "Please go see Neinheart.",
	},
	[20803] = {
		start = {
			pages = {
				"I have need of you, but it must be kept secret. The forces of darkness seem more directed as of late. We must ensure the Empress's safety. I need you to gather materials to reinforce the barrier around Cygnus.",
			},
			yes = {
				"Bring me #b#e50 Curse Eye Tails#k#n. It will require a trip to the Green Tree Trunk and Tree Trunk Nest 1 in Ellinia. Please hurry back.",
			},
			no = "I will not trust anyone else with this task. Come back when you're ready.",
		},
		finish = {
			pages = {
				"Do not tell a soul what I've told you, not even Empress Cygnus herself. Anyone could be a spy.",
			},
			yes = {
				"I'll contact you again shortly.",
			},
		},
		waiting = "Bring me #b#e50 Curse Eye Tails#k#n. It will require a trip to the Green Tree Trunk and Tree Trunk Nest 1 in Ellinia. Please hurry back.",
	},
	[20804] = {
		start = {
			pages = {
				"I heard you and Neinheart have been quite the pair lately! Is something going on?\r\n#L0##bUh, it's nothing, your highness. Neinheart is just helping me, um, find my father. That's all.#l\n#k",
				"I see. I can't help but feel like people are hiding their troubles to keep me from being upset..\r\n#b(Does she know?)\r\n#kIt's not like I can't deal with things. I'd do anything in my power to fulfill Lady Aria's dreams, I just worry sometimes that people think I'm too frail...",
			},
			yes = {
				"Oh, sorry to gripe at you. Thank you for taking the time to hear me out. It feels good to speak my mind. Just let everything go out the other ear, okay? Hehehe!",
			},
			no = "You don't feel like listening to me?",
		},
	},
	[20805] = {
		start = {
			pages = {
				"Mihile, there have been reports of monsters on Victoria Island acting strangely. They're moving in an organized manner, and more aggressively than we're used to... Would you investigate the Cold Eyes in Ellinia?",
			},
			yes = {
				"Go to the North Forest Lot in Ellinia and hunt #b#e80 Cold Eyes#k#n, examine them, and report back to me.",
			},
			no = "Now is not the time for a change of heart.",
		},
		finish = {
			pages = {
				"Did you find anything suspicious?\r\n#L0##bThe monsters alone were not much different from before, but I can definitely tell that they are increasing in population. They're also moving in an organized manner.#l\n#k",
				"I see. If this is all true, we'll need to carry out a more thorough investigation. Thank you for your work.",
			},
		},
		waiting = "Go to the North Forest Lot in Ellinia and hunt #b#e80 Cold Eyes#k#n, examine them, and report back to me.",
	},
}

type Step = {
	quest: number,
	start: boolean?,
	finish: boolean?,
	waiting: boolean?,
}

-- What each NPC offers, ends or reminds bulb-less, in story order
local steps: { [number]: { Step } } = {
	[mihile.npc.neinheart] = {
		{ quest = 20770, start = true },
		{ quest = 20778, start = true, finish = true },
		{ quest = 20779, start = true },
		{ quest = 20786, start = true, finish = true },
		{ quest = 20795, start = true },
		{ quest = 20797, start = true, finish = true },
		{ quest = 20800, start = true, finish = true },
		{ quest = 20802, finish = true },
		{ quest = 20803, start = true, finish = true },
		{ quest = 20805, start = true, finish = true },
	},
	[mihile.npc.empress] = {
		{ quest = 20787, start = true, finish = true },
		{ quest = 20796, start = true, finish = true },
		{ quest = 20804, start = true, finish = true },
	},
	[mihile.npc.kiku] = {
		{ quest = 20770, finish = true },
		{ quest = 20771, start = true, finish = true, waiting = true },
		{ quest = 20772, start = true, finish = true, waiting = true },
		{ quest = 20773, start = true, finish = true, waiting = true },
		{ quest = 20774, start = true, finish = true, waiting = true },
		{ quest = 20775, start = true, finish = true, waiting = true },
		{ quest = 20776, start = true, finish = true, waiting = true },
		{ quest = 20777, start = true, finish = true },
		{ quest = 20802, start = true, waiting = true },
	},
	[story.npc.tenBoogies] = {
		{ quest = 20779, finish = true },
		{ quest = 20780, start = true, finish = true, waiting = true },
		{ quest = 20781, start = true, waiting = true },
		{ quest = 20788, start = true, finish = true },
		{ quest = 20789, start = true, waiting = true },
	},
	[story.npc.winston] = {
		{ quest = 20781, finish = true },
		{ quest = 20782, start = true, finish = true, waiting = true },
		{ quest = 20783, start = true, waiting = true },
		{ quest = 20789, finish = true },
		{ quest = 20790, start = true, finish = true, waiting = true },
		{ quest = 20791, start = true, finish = true, waiting = true },
	},
	[story.npc.irena] = {
		{ quest = 20795, finish = true },
		{ quest = 20799, start = true, finish = true },
		{ quest = 20801, start = true, finish = true },
	},
	[story.npc.roca] = {
		{ quest = 20798, start = true, finish = true, waiting = true },
	},
}

local function dialog(side: Side?): Dialog
	return { playerSpeaks = if side ~= nil then side.player else nil }
end

-- A page with #L<n># choices is a menu, any other a Next page
local function showPage(npc: Npc, text: string, options: Dialog)
	if string.find(text, "#L", 1, true) ~= nil then
		npc:askMenuText(text, options)
	else
		npc:sayNext(text, options)
	end
end

local function closeWith(npc: Npc, side: Side?)
	local lines = if side ~= nil then side.yes else nil
	if lines == nil then
		return
	end
	local options = dialog(side)
	for index, line in lines do
		if index < #lines then
			npc:sayNext(line, options)
		else
			npc:sayOk(line, options)
		end
	end
end

local function offer(npc: Npc, quest: Quest): boolean
	local entry = talk[quest.id]
	local side = if entry ~= nil then entry.start else nil
	local options = dialog(side)
	if side == nil or #side.pages == 0 then
		if not npc:askAccept(`Will you take on #b#y{quest.id}##k?`) then
			return false
		end
	else
		local pages = side.pages
		for index = 1, #pages - 1 do
			showPage(npc, pages[index], options)
		end
		if not npc:askAccept(pages[#pages], options) then
			local no = side.no
			if no ~= nil then
				npc:sayOk(no, options)
			end
			return false
		end
	end
	if not quest:start(npc.id) then
		npc:sayOk(kRoomText)
		return false
	end
	closeWith(npc, side)
	return true
end

local function finish(npc: Npc, quest: Quest): boolean
	local entry = talk[quest.id]
	local side = if entry ~= nil then entry.finish else nil
	if side ~= nil then
		local options = dialog(side)
		for _, page in side.pages do
			showPage(npc, page, options)
		end
	end
	if not quest:complete(npc.id) then
		npc:sayOk(kRoomText)
		return false
	end
	closeWith(npc, side)
	return true
end

-- A declined offer lets the later branches speak, yet the NPC's own talk stays out
local declinedBy: { [number]: boolean } = {}

function story.takeDeclined(user: User): boolean
	local declined = declinedBy[user.id] == true
	declinedBy[user.id] = nil
	return declined
end

-- The first step this NPC can start or end, a talk quest ending in the same talk
local function runSteps(npc: Npc, user: User, list: { Step }): boolean
	for _, step in list do
		local quest = user:quest(step.quest)
		if step.start and quest.state == mihile.kNotStarted and quest:canStart(npc.id) then
			if not offer(npc, quest) then
				declinedBy[user.id] = true
				return false
			end
			if step.finish and quest:canComplete(npc.id) then
				finish(npc, quest)
			end
			return true
		end
		if step.finish and quest.state == mihile.kStarted and quest:canComplete(npc.id) then
			finish(npc, quest)
			return true
		end
	end
	for _, step in list do
		local entry = talk[step.quest]
		local line = if entry ~= nil then entry.waiting else nil
		if step.waiting and line ~= nil and user:questState(step.quest) == mihile.kStarted then
			npc:sayOk(line)
			return true
		end
	end
	return false
end

-- A Recruit Training Grounds copy for the open training (130020000 in00)
function story.enterTrainingGrounds(user: User)
	if mihile.isMihile(user) then
		for _, entry in trainingGrounds do
			if user:questState(entry.quest) == mihile.kStarted then
				user:createInstance(story.event.recruit, entry.field)
			end
		end
	end
	user:message("The Recruit Training Grounds are closed.")
end

-- A Monster Pen copy for the open document search (130020000 mob00)
function story.enterMonsterPens(user: User)
	if mihile.isMihile(user) then
		for _, entry in monsterPens do
			if user:questState(entry.quest) == mihile.kStarted then
				user:createInstance(story.event.recruit, entry.field)
			end
		end
	end
	user:message("The Monster Pens are locked.")
end

-- Chromile's Tent (102010000 tent00): the assailant's spot after 20784, else the Jr. Boogie camp
function story.enterTent(user: User)
	if not mihile.isMihile(user) then
		user:message("A worn-out tent. There is nothing to see here.")
		return
	end
	local tent = user:quest(story.quest.forgottenTent)
	if tent.state == mihile.kStarted and tent.record ~= kTentFound then
		tent:setRecord(kTentFound)
	end
	local movement = user:questState(story.quest.suspiciousMovement)
	if movement == mihile.kCompleted and user:questState(story.quest.truthSoCruel) == mihile.kNotStarted then
		user:createInstance(story.event.tent, story.field.assailantTent)
	end
	if tent.state ~= mihile.kNotStarted then
		user:createInstance(story.event.tent, story.field.boogieTent)
	end
	user:message("A worn-out tent. There is nothing to see here.")
end

local function spawnAssailants(field: Field)
	for _, spot in assailantSpots do
		field:spawnMobs(assailantMob, spot.x, spot.y, kAssailantsPerSpot)
	end
end

-- The Worn Tent (1106008) in a 913070410 copy: 20783 to 20785
function story.wornTent(npc: Npc, user: User)
	local thought: Dialog = { playerSpeaks = true }
	if not mihile.isMihile(user) or user.instanceId == 0 or user.fieldId ~= story.field.boogieTent then
		npc:sayOk("(A worn-out tent. Nobody has lived here for years.)", thought)
		return
	end
	local tent = user:quest(story.quest.forgottenTent)
	if tent.state == mihile.kStarted and tent:canComplete() then
		finish(npc, tent)
		return
	end
	local movement = user:quest(story.quest.suspiciousMovement)
	if movement.state == mihile.kNotStarted then
		if not movement:canStart() then
			npc:sayOk("(A worn-out tent. Nobody has lived here for years.)", thought)
			return
		end
		if not npc:askYesNo("(You get the feeling you're being watched... Investigate the tent?)", thought) then
			return
		end
		if not movement:start() then
			return
		end
	end
	if movement.state == mihile.kStarted then
		if movement:canComplete() then
			movement:complete()
		elseif user.field:mobCount(assailantMob) > 0 then
			npc:sayOk("(The Unidentified Assailants are still around. Defeat them first!)", thought)
			return
		else
			spawnAssailants(user.field)
			npc:sayOk("(Unidentified Assailants are leaping out from behind the tent!)", thought)
			return
		end
	end
	local truth = user:quest(story.quest.truthSoCruel)
	if truth.state == mihile.kStarted and truth:canComplete() then
		finish(npc, truth)
		return
	end
	if movement.state == mihile.kCompleted and truth.state == mihile.kNotStarted then
		npc:sayNext("(Someone is hiding behind the tent. After him!)", thought)
		user:warp(story.field.assailantTent)
	end
	npc:sayOk("(A worn-out tent. Nobody has lived here for years.)", thought)
end

-- q20784s: the self start, all action
function story.suspiciousMovement(npc: Npc, user: User, quest: Quest)
	if quest.state ~= mihile.kNotStarted or not quest:start() then
		return
	end
	npc:speaker(story.npc.wornTent):sayOk(
		"(You get the feeling you're being watched... Investigate the #bWorn Tent#k on the Perion Southern Ridge.)",
		{ playerSpeaks = true }
	)
end

-- q20785s and the assailant's click: the Say 20785 scene, then the start
function story.truthSoCruel(npc: Npc, user: User, quest: Quest): boolean
	if not mihile.isMihile(user) or quest.state ~= mihile.kNotStarted or not quest:canStart(story.npc.assailant) then
		return false
	end
	local entry = talk[quest.id]
	local side = if entry ~= nil then entry.start else nil
	if side ~= nil then
		local pages = side.pages
		for index = 1, #pages - 1 do
			showPage(npc, pages[index], {})
		end
		npc:sayOk(pages[#pages])
	end
	if quest:start(story.npc.assailant) then
		user:showNpc(story.npc.assailant, false)
	end
	return true
end

-- Kiriru with 20779 open: Neinheart's boat straight to Perion
function story.kiriru(npc: Npc, user: User): boolean
	if not mihile.isMihile(user) or user:questState(story.quest.cluesToPerion) ~= mihile.kStarted then
		return false
	end
	local choice = npc:askMenu("Neinheart has a boat ready for you. Where would you like to go?", {
		`#m{story.field.perion}# (Neinheart's boat)`,
		"Victoria Island",
	})
	if choice == 0 then
		user:warp(story.field.perion)
	else
		user:warp(story.field.victoriaBound)
	end
	return true
end

-- mihailFlower0: a Rare Fire Flower while 20796 still needs one
function story.fireFlower(user: User, reactor: Reactor)
	if
		user:questState(story.quest.slowerThanWind) == mihile.kStarted
		and user:itemCount(rareFireFlower) < kFireFlowersNeeded
	then
		reactor:dropItem(rareFireFlower)
	end
end

function story.npcTalk(npc: Npc, user: User): boolean
	if not mihile.isMihile(user) then
		return false
	end
	if npc.id == story.npc.assailant then
		return story.truthSoCruel(npc, user, user:quest(story.quest.truthSoCruel))
	end
	local list = steps[npc.id]
	return list ~= nil and runSteps(npc, user, list)
end

return story
