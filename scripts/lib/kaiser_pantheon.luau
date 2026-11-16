--!strict
-- Pantheon story of Kaiser, Angelic Buster and the Shade: steps, battles
local kaiser = require("lib/kaiser")
local shade = require("lib/shade")

local pantheon = {}

pantheon.kNotStarted = kaiser.kNotStarted
pantheon.kStarted = kaiser.kStarted
pantheon.kCompleted = kaiser.kCompleted
pantheon.kSharedInstance = kaiser.kSharedInstance
-- The record a step quest's complete demand reads (Check.img infoex value 1)
pantheon.kCleared = "1"

pantheon.quest = {
	awakening = 25720,
	fateAndGrandis = 25721,
	strength = 25722,
	dragonLinkPractice = 25723,
	failedTransformation = 25724,
	wheresTear = 25725,
	mockingOfVelderoth = 25726,
	consolingTear1 = 25727,
	consolingTear2 = 25728,
	competingForResources = 25729,
	callToAnswer = 25730,
	assistingKylan = 25731,
	assistingCartalion2 = 25732,
	angelicBuster = 25733,
	fenellesAdvice = 25734,
	evilAuras = 25735,
	reportToCartalion = 25736,
	northSanctumPatrol = 25737,
	anorsRequest = 25738,
	southSanctumPatrol = 25739,
	christinasRequest = 25740,
	southSanctumDuty = 25741,
	suspiciousCrowd = 25742,
	westSanctum = 25743,
	stolenRelic = 25744,
	fenellesConcern2 = 25745,
	reclaimingTheRelic = 25746,
	sweepingTheEnemyBase = 25747,
	enemyMastermind = 25748,
	shieldPatrol = 25749,
	deterrence = 25750,
	specterInvasion = 25751,
	summoningRitual = 25752,
	buyingTime = 25753,
	goldenOpportunity = 25754,
	fatalTrap = 25755,
	counterattack = 25756,
	victoryAndDefeat = 25757,
	velderothInTerror = 25758,
	laughing = 25759,
	gang = 25760,
	shortGoodbye = 25761,
	councilsDecision = 25762,
	interdimensionalPortal = 25763,
	sealBreaking = 25764,
	portalOperation = 25765,
	worldApart = 25766,
	meetingTheLocals = 25767,
	lightWarmUp = 25788,
	assistingCartalion1 = 25809,
	fenellesConcern1 = 25810,
	fenellesConcern3 = 25811,
}

-- Record-only quests the battles fill, read by the complete demands
pantheon.record = {
	shieldPatrol = 25796,
	deterrence = 25797,
	specterInvasion = 25798,
	summoningRitual = 25799,
	buyingTime = 25800,
	counterattack = 25801,
	evilAuras = 25802,
	southSanctumDuty = 25803,
	westSanctum = 25804,
	stolenRelic = 25805,
}

pantheon.field = {
	pantheon = 400000000,
	temple = 400000001,
	eastSanctum = 400010000,
	eastBorder = 400010200,
	suspiciousBaseEntrance = 400010500,
	hideoutInterior3 = 400010503,
	officialsSpace = 400010510,
	westSanctum = 400020000,
	westBorder = 400020200,
	heliseumHideout = 400020300,
	southSanctum = 400030000,
	hereticTempleEntrance = 400030600,
	northBorder = 400040200,
	vacantLot = 940000000,
	vacantLotEnd = 940000020,
	nearPantheon = 940000030,
	nearSouthSanctum = 940000040,
	hideoutScene = 940000060,
	nearWestSanctum = 940000070,
	nearWestSanctumEnd = 940000090,
	westSanctumScene = 940000100,
	westSanctumRansacked = 940000110,
	executivesRoom = 940000120,
	eastBorderBattle = 940000140,
	southBorderBattle = 940000150,
	counterattack = 940000160,
	counterattackEnd = 940000170,
	eastBorderFarewell = 940000180,
	kerningSquareLobby = 103040000,
}

pantheon.npc = {
	harpoon = 3000008,
	maroon = 3000009,
	nefariousPriest = 3000110,
	magnus = 3000131,
}

pantheon.mob = {
	nefariousPriest20 = 9300536,
	nefariousPriest21 = 9300537,
	nefariousPriest22 = 9300538,
	nefariousPriest25 = 9300539,
	nefariousPriest26 = 9300540,
	nefariousPriest27 = 9300541,
	nefariousPriest28 = 9300542,
	nefariousPriest30 = 9300544,
	fadedBattleHound = 2400015,
	fadedShieldbearer = 2400016,
	fadedWarrior = 2400018,
	fadedMagician = 2400019,
	fadedReaper = 2400020,
	fadedShieldbearer34 = 9300651,
	fadedGuerrilla30 = 9300652,
	fadedWarrior31 = 9300653,
	vanishingShieldbearer = 9300812,
	vanishingGuerrilla = 9300813,
	vanishingWarrior = 9300814,
}

pantheon.item = {
	laloongTail = 4000709,
	magnusLetter = 4033347,
}

-- The Laloong Tails 25729's race asks for
pantheon.laloongTails = 30

-- A step's solo instance and the record or item its clear leaves
export type Instanced = {
	event: string,
	field: number,
	record: number?,
	item: number?,
}

pantheon.instanced = {
	[25729] = { event = "kaiser_25729", field = 940000060 },
	[25735] = { event = "kaiser_25735", field = 940000000, record = 25802 },
	[25741] = { event = "kaiser_25741", field = 940000040, record = 25803 },
	[25743] = { event = "kaiser_25743", field = 940000100, record = 25804 },
	[25744] = { event = "kaiser_25744", field = 940000070, record = 25805 },
	[25748] = { event = "kaiser_25748", field = 940000120, item = 4033347 },
	[25749] = { event = "kaiser_25749", field = 940000140, record = 25796 },
	[25750] = { event = "kaiser_25749", field = 400040200, record = 25797 },
	[25751] = { event = "kaiser_25749", field = 400010200, record = 25798 },
	[25752] = { event = "kaiser_25749", field = 400020200, record = 25799 },
	[25753] = { event = "kaiser_25753", field = 940000150, record = 25800 },
	[25756] = { event = "kaiser_25756", field = 940000160, record = 25801 },
	[25761] = { event = "kaiser_25761", field = 940000180 },
} :: { [number]: Instanced }

-- One side of a quest's talk, its answers and whose lines they are
export type Side = {
	pages: { string },
	yes: { string }?,
	no: string?,
	-- The player's own lines: a window quest with no demand NPC on that side
	player: boolean?,
}

export type Talk = {
	start: Side?,
	finish: Side?,
	-- What the end NPC says while the end demand is not met
	waiting: string?,
}

-- Quest.wz Say.img of the line, page for page
pantheon.talk = {
	[25713] = {
		start = { pages = { "Kaiser...\r\n#L0##bAah, the previous Kaiser?#l\n#k", "Indeed. You've reached your full potential...become the Grand Kaiser.\r\n#L0##bIt is true! I don't fully understand it, but the power...it burns within me! This is AWESOME!#l\n#k", "Marvelous! Now, I have one final gift for you...to commemorate your true awakening. Are you prepared?" }, yes = { "Excellent. You will find me at #m400000001#." }, no = "Don't be so modest. Your will surges forth! Accept my gift! Do it!" },
		finish = { pages = { "Superb. You have attained the rank of Grand Kaiser even faster than I." }, yes = { "Do all that you can to protect Nova and Grandis. This is your fate." } },
	},
	[25720] = {
		start = { pages = { "This is awesome...I'm Kaiser! The ultimate warrior of Nova! I feel like I could punch a giant in the face! But...are my powers truly awesome? I should ask #p3000001#." }, yes = { "#b#p3000001##k is at #b#m400000001##k.", "Press #r#e[W]#n#k key to check your location on the map.", "For main quests, follow the #v03800329# icon above your head to arrive at your destination.\n" }, no = "I think we need to think about this more.", player = true },
		finish = { pages = { "What's going on? Kaiser?\r\n#L0##bI...what? Kaiser? Is...is that me? Really?#l\n#k", "This must be confusing for you. Okay, Kaiser is Nova's greatest warrior. There is always a Kaiser...when the old one passes away, his power and memories pass to a new one. This is what's happened to you.\r\n#L0##bI do feel something...some kind of power...fight power.#l\n#k", "That's the Nova Essence. This proves you are Kaiser. When I found Kaiser during the battle at #m400010000#, the feeling I got was the same." } },
	},
	[25721] = {
		start = { pages = { "I have something to tell you about Kaiser. Are you ready to hear it?" }, yes = { "You have a grand destiny ahead of you. Let me know when you are ready for it. I will tell you everything I know." }, no = "There is more we must discuss. Tell me when you are ready." },
	},
	[25722] = {
		start = { pages = { "I must teach you how to use the Power of Kaiser. Are you ready?" }, yes = { "In order to use the Power of Kaiser properly, you must understand the #bDragon Link#k system.", "It may seem complicated, but I know you'll get the hang of it." }, no = "This is overwhelming, I know. Collect yourself, and return." },
		finish = { pages = { "Allow me to use the #b#q61001101##k skill as an example. Press #rFoward#b, #rDown#b, and Normal Attack#k to use the skill.\r\n#b<#q61001101# Dragon Link>\r\n#v03800327#\r\n#rNote 1: #bAssign skills to the Dragon Link window to use them. \r\n#rNote 2: #bYou can activate skills quickly by holding the directions and pressing Attack rapidly.\r\n#L0##bThat sounds tough, but I can master it.#l\n#k", "Of course, you can also assign the #b#eskill icon to a Quick Slot or Hotkey#n#k, #rjust like other skills#k. #k\r\n#L0##bThat seems too easy. Won't the Dragon Link make my skills more buff and mighty?#l\n#k", "It will. Dragon Link skills will fill up your Morph Gauge faster, and recover your health.\r\n#b#e* Dragon Link Effect#n\r 1. Fills up Morph Gauge faster.\r 2. Steals monster HP to heal you.\r\n" }, yes = { "Don't forget my lessons, or you will never live up to the power of Kaiser. If you get confused, press the #bMorph Gauge Window Expand Button#k or #bHelp Button (?)#k to get a reminder." } },
	},
	[25723] = {
		start = { pages = { "Yes...the Dragon Link is my ticket to ultimate power! I should start smashing things with this immediately!" }, yes = { "Go out and use the Flame Surge on a monster. #b#o2400000##k at #b#m400020100##k or #b#m400010100##k may be suitable for practice. I guess #b10 times#k would be enough.\n\n<Flame Surge Command>\n#v03800327#\n" }, no = "I'm nearly too excited to start. I must first calm my pounding heart before I start pounding upon monsters.", player = true },
		waiting = "The Dragon Link is activated when it is used on a monster.\nGo out to #b#m400020100##k or #b#m400010100##k to use the Dragon Link on #b#o2400000##k.\n",
	},
	[25724] = {
		start = { pages = { "M-my power...it cannot be contained! YES!!", "That was...incredible. It's like my arms are lightning bolts and my legs are tornadoes. Does this power even have a limit? Should I try to find it?" }, yes = { "Of COURSE I should push it to the limit! Okay! I'm going to pump up my Morph Gauge.\n\n<Morph Gauge>\n#v03800328#\n" }, no = "Part of me thinks I should rest...but the rest of me wants to find that limit! Come on, self!", player = true },
		waiting = "I need to crush more things with my Dragon Link. Watch out, #bmonsters#k...Kaiser's got your number.",
	},
	[25725] = {
		start = { pages = { "Yes! Kaiser's abilities are everything I dreamed of. I should give these pitiful monsters a break. Not a long one, though. Say...didn't something happen to #b#p3000105##k? Cursed by the Relic, or something like that? I was too busy powering up with Kaiser juice. I should see how #b#p3000105##k is doing. She's nice." }, yes = { "I guess #p3000007# might know where #p3000105# went? #p3000007# should be at #m400000000# so I should visit there." }, no = "I am concerned about #p3000105#. I mean, I've got some pretty huge problems to deal with, but #p3000105# still has it pretty rough. I really should do something about #p3000105#...", player = true },
		finish = { pages = { "Oh, hey there #h0#! Or is it Kaiser now? Mister bigshot now, huh. Is there something I can do for your high-and-mighty-ness?" }, yes = { "#p3000105#? Come to think of it, I think I saw #b#p3000105##k...somewhere. Gimme a moment to jog my memory..." } },
	},
	[25726] = {
		start = { pages = { "Ah, there we go. Had to get the ol' brain gears turning. You want to know where #b#p3000013##k went?" }, yes = { "I do recall that I saw #b#p3000013##k going west. Maybe she's at #b#m400020300##k. She tends to shut herself up in the hideout when she's upset. Of course, you already know that.", "Don't you know? #p3000013# was cursed by the Relic. If she didn't always stick her face into things, she'd be better off. I mean, courage is great and all, but you need the power to back it up! Eh, you know that better than me, though. I still feel bad for her. I'll visit #b#m400020300##k after work." }, no = "What? But I thought... Dangit, don't waste my time like that!" },
		finish = { pages = { "Oh! #h0#. I didn't... You're Kaiser now, aren't you? Yeah, that's awesome.\r\n#L0##bWhere've you been, #p3000013#? I was looking for you.#l\n#k", "Me? I've been...here, I guess. With these things stuck to me. It's okay, though, I'm used to it. Heh. Heh.\r\n#L0##bOh. Well...as long as you're happy about it.#l\n#k", "Oh, I wouldn't say I'm happy. I thought I could gain some magic with these things stuck to me...but I just ended up ruining our relic. So, maybe I feel less \"happy\" and more \"dumb\"." }, yes = { "Is #p3000007# worried about me, too? Man...I just ruin everyone's day, huh? Seriously, though, I'm fine. You shouldn't worry. " } },
	},
	[25727] = {
		start = { pages = { "#p3000013# says she is fine, but...something seems wrong. Does she need cheering up? Is that one of my awesome new powers? I have to try...for #p3000013#'s sake!" }, yes = { "Hey...didn't #p3000013# like those Sparkling Rocks we used to play with? Yeah, she was always a big rock fan. Got mad when I'd throw them at her for some reason. Man, doesn't #p3000013# know rocks are for throwing?", "I'll get that girl some rocks. Girls love rocks. Plus, I get to smash #b#o2400003##k things at #b#m400030300##k. I'll do that 'till I get #b#t04033342# x20#k for #p3000013#. This is the best plan." }, no = "#p3000013# is always so cheerful...but not so much today. What can I do to fix this?", player = true },
		finish = { pages = { "Look at all the rocks! No one can be sad with this many rocks. Time to get them to #p3000013#!" }, yes = { "Wait...wait. Do girls like rocks? Or am I confusing them with flowers again? Blast it all, I think I meant flowers. My awesome Kaiser powers must be mucking up my brain. Don't worry, #b#p3000013##k, I'm totally going to cheer you up with...something." }, player = true },
		waiting = "Why don't I have #b#t04033342##k x20fmf yet? I need #b#t04033342##k from #b#m400030300##k. I should go there. Yes, that is a good plan.",
	},
	[25728] = {
		start = { pages = { "Yeah, I need flowers. Ladies like flowers...and #p3000013# isn't a lady, but she's close enough." }, yes = { "I'm going to punch #b#o2400001##k guys at #b#m400030100##k until #b#t04033341# x30#k comes out." }, no = "Man, #p3000013# is trying to be cheerful, but my incredible Kaiser insight tells me she's pretty bummed. I'm her coolest friend, so I need to do something about this.", player = true },
		finish = { pages = { " Oh, it's #h0#! Again. You were gone, but you came back! That's...neat.\r\n#L0##bYep. And I brought you something because you look so sa...because you're so depre...just because.\rR-really? For me?#l\n#k", "Oh, #b#t04033341##k. I was kinda hoping for some shiny stones, but these are cool too. Thanks.\r\n#L0##bReally? Why didn't you t...I mean, yeah...glad you like them...stuff.#l\n#k", "Well, I should get going, I have some things to take care of." }, yes = { "See you." } },
		waiting = "I better get a ton of those #t04033341# things. I guess they're like swords...more is always better.",
	},
	[25729] = {
		start = { pages = { "Hey, what did you do to #p3000013#? She booked it out of here in a hurry. And after I came all this way to comfort her...\rSo, since we're not busy...how about you and me have a little hunting match?\r\n#L0##bThat's cool, but I don't get why you want me to kick your butt like that right now.#l\n#k", "Well, I thought you might need some training since you became Kaiser. And maybe a little humbling. Eh? Eh?\r\n#L0##bOh, I'm gonna train all right. I'm gonna train you right into the ground.#l\n#k", "Then, let's do this thing!" }, yes = { "Okay, so, we'll see who can defeat #b#o2400005##k monsters at #b#m400040100##k, gather #b#t4000709# x30#k, and return to the hideout first. Sound good? Then, let's go!" }, no = "Pfft, way to take your Kaisering seriously. Someone with some guts should have gotten the power." },
		finish = { pages = { "Whoa, you're back already? Geez Kaiser, way to overdo it. You don't have to blow all your power at once.\r\n#L0##bHey, if you can't stand the heat, get out of the volcano.#l\n#k", "Hah. Just kidding." }, yes = { "Well, I should have known better than to challenge the great and powerful Kaiser. Yeah, us simple knights should know our place.", "Good work. Now, if you'll excuse me, I have IMPORTANT things to do." } },
		waiting = "Whatever. Don't you disappoint me!",
	},
	[25730] = {
		start = { pages = { "Someone great once said that with great power, comes great responsibility. I've got great power coming out of my ears, so I guess I should do something to help Nova with it. Maybe some people in town could use my immense help?" }, yes = { "#p3000003#'s always busy with his science...stuff. I bet he needs burly help. Okay self, get to #b#m400000001##k and look for #b#p3000003##k! Let's do this!" }, no = "...Or maybe I could beat up some more monsters first, and then be helpful.", player = true },
		finish = { pages = { "Hm? Oh hey, Kaiser! You're just in time...I need some burly help with something. You up for it?" }, yes = { "Hey Kaiser. I don't need any heavy lifting or monster beating right now, but come back in a bit and I might have something for you to do." } },
	},
	[25731] = {
		start = { pages = { "Sorry to keep you waiting. You said you came here to help me?" }, yes = { "Great. I just ran out of medicine ingredients. Can you bring me some #t04000705#? You can get #t04000705# from #b#o2400001##k at #b#m400030100##k. I need about 50, since I'm not going to be hunting them myself." }, no = "I must have heard you wrong?" },
		finish = { pages = { "That was quick! Hey, let me whip some of this stuff up, and you can have a sample. You know how to open your Inventory, right? The hotkey is 'I'." }, yes = { "I'll feel bad if you just help me out. You shouls spread the love! Lemme think, who else could use your help..." } },
		waiting = "I need more #t04000705#, remember? Go smash some things and get me 50 of them.",
	},
	[25732] = {
		start = { pages = { "Oh, I've got it. People have been complaining about #b#o2400006##k around Pantheon, what with them trying to eat travelers and all. We need to cut their numbers back, so do you think you can take out #e1000#n of them?\r\n#L0##bSure, I can sm...Wait, 1000 of them? Isn't that kind of insane?#l\n#k", "Ha! Ha! I am just kidding, Kaiser. You're pretty gullible." }, yes = { "The #o2400006# creatures aren't THAT big of a problem. Just defeat #b70#k of them. #b#o2400006##k monsters hang out at #b#m400010300##k." }, no = "Are you sure? I thought you had some supreme power tucked away in that armor of yours. I guess you're not the hero I was expecting..." },
		finish = { pages = { "Very nice! You seem to be getting the hang of this Kaiser thing." }, yes = { "Keep it up!" } },
		waiting = "Come on, 70 is way less than 1000. Why aren't you done yet? Did you get lost? The #o2400006# is at #m400010300#.",
	},
	[25733] = {
		start = { pages = { "Oh, Kaiser. Have you heard about the #bAngelic Buster#k, by chance?\r\n#L0##bAn...gel... What?#l\n#k", "Angelic Buster. The cute new superhero?" }, yes = { "I don't know how she knows, but she solves the problems that people are struggling with. Also, she's pretty cute." }, no = "How could you miss her? Don't tell me you're spending too much time fighting to keep up with the news." },
		finish = { pages = { "You two might have to compete on the heroing! Ha! Ha!" } },
	},
	[25734] = {
		start = { pages = { "Sorry...#bAngelic Buster#k tends to get people off-topic. Anyways, you don't need to mess with all the trivial stuff in town. The #bprevious Kaiser#k was a role model for all the knights and was always willing to deal with the most dangerous matters. Maybe you should be aiming higher.", "You do good work, but I think you can do much, much more. Go see #p3000001#. She might have some suggestions." }, yes = { "#p3000001# is in Pantheon. Go on already!" }, no = "#p3000001# always gives valuable advice. Pay her a visit." },
		finish = { pages = { "Welcome, Kaiser. I have heard of your exploits in town. You are already coming into your own, and yet...you come seeking advice?\r\n#L0##bI guess so. #p3000000# said you might have some suggestions for me.#l\n#k", "#p3000000# sent you? Hm...I know what he wants me to say. He wants me to tell you to lead the knights. However, Kaiser is never all-powerful when he first awakens. I have known three Kaisers, and each started as you have. It seems Kaiser and #p3000013# are both fast approaching their destinies...\r\n#L0##b#p3000013#? What's with her?#l\n#k", "Oh. You must not have heard. #p3000013# left to seek her fortune. She seemed...inspired." }, yes = { "Kaiser seeks to fulfill the people's expectations, and #p3000013# seeks to prove herself in her own way. And yet...this is not the true path for either of you." } },
	},
	[25735] = {
		finish = { pages = { "I better tell #p3000000# about those Nefarious Priests. Nefariousness shall not go unpunished!" }, player = true },
		waiting = "Well, I screwed that up. Maybe I can give it another shot...",
	},
	[25736] = {
		start = { pages = { "I'm sure that guy was one of the Nefarious Priests that I saw at the East Sanctum. I don't have any evidence...but do heroes really need evidence? Should I tell #p3000000# about this?" }, yes = { "Yeah, I better tell him. Better to smash your foes before they can work their evil. All right, #p3000000#! I'm coming!" }, no = "Ehh...I guess I should find something to back this up. But is there anything?", player = true },
		finish = { pages = { "What's going on?\r\n#L0##bSo, there were these Nefarious Priests...#l\n#k", "Wait, these are the same guys that attacked the East Sanctum? Do you have any proof? I don't wanna end up in a trap like the last guy..." }, yes = { "Look, Kaiser...I appreciate your help, but I can't turn on the priests without evidence. Why don't you check on the other sanctums for now? You'll be a bigger help on the front lines..." } },
	},
	[25737] = {
		start = { pages = { "The Nefarious Priests might attack the other sanctums at any time. We need to let the priests in each sanctum know about this." }, yes = { "First, head to #m400040000# and let them know about a possible attack. I guess #b#p3000004##k is at #b#m400040000##k." }, no = "Well, if you think you have more important things to do, I'll just wait. I...can't think of what else I could do now..." },
		finish = { pages = { "Hey, #h0#. Oops...I mean Kaiser! Ha ha. Do I really need to be so formal with you?" }, yes = { "So, the goons that attacked the East Sanctum might attack this place? Cool! We need some excitement around here. Oh, relax, I'll beef up the defenses." } },
	},
	[25738] = {
		start = { pages = { "Oh, hang on. Before you go, could you help me with something? I'm kinda stuck here, but I need some stuff for my research." }, yes = { "Woo! Okay, defeat #b#o2400002##k near here and bring me #b40#k #b#t4000706##k items. Big, bad Kaiser can handle that, right?" }, no = "Aww, c'mon Kaiser! It's not like you're doing anything important right now." },
		finish = { pages = { "Nice! Thanks. Oh, while you were out, the Angelic Buster dropped by! You should have seen her...she's so hot in her little... Anyway, she also warned me about a possible attack, so I better be prepared. You know what they say, \"If a cute girl says it, it must be true.\"\r\n#L0##bWho is this Angelic Buster person? And why are they muscling in on my hero business? I don't think I like them.#l\n#k", "Eh, relax. Things are strange these days." }, yes = { "I asked the Angelic Buster to help me out, so I hope she comes back soon! I've gotta get my camera ready. See ya!" } },
		waiting = "Kaiser can count, right? I mean, it might not be one of your powers, but you know this isn't 40 #t4000706# items, yeah? Go to #m400040300# and defeat #o2400002#.",
	},
	[25739] = {
		start = { pages = { "What, you're not heading to the other sanctums? For shame!\r\n#L0##bI will when you STOP TALKING.#l\n#k", "Geez, calm down. We're cool here, so head off to #m400030000#? I'm a little worried about the lovely #p3000005#." }, yes = { "#m400030000# is on the south side of #m400000000#. You know the way, right? If not, you can ask someone else." }, no = "No time to goof off now, Kaiser! There's work to be done!" },
		finish = { pages = { "#h0#, what are you doing here? Did you come to see me?" }, yes = { "Oh, we might be attacked. Gee, you know just what a girl likes to hear. You know I don't like fighting. Wait...does that mean you're going to stay and help? Because I like that plan." } },
	},
	[25740] = {
		start = { pages = { "You should have just said you came here to see me, darling.\r\n#L0##bWhat the heck are you talking about?#l\n#k", "Don't play dumb with me, hot stuff. Just because you're Kaiser now, things don't have to be all business...\r\n#L0##bHey, did you miss that part where I told you you're going to be attacked?#l\n#k", "Hmph. I can tighten security and toy with you at the same time, can't I? At the very least, you're going to help us keep our heads, right?" }, yes = { "That's what I like to hear. Why not warm up on some #o2400004# monsters near South Sanctum. #o2400004# monsters sometimes attack our travelers, but I'm a lover, not a fighter. Cut down #b#o2400004# x50#k at #b#m400030500##k. I'll be waiting for you when you return." }, no = "Seriously? Look at me and tell me that I'll be fine against an invasion." },
		finish = { pages = { "I knew I could count on you, #h0#. Now I can focus on the important things, like where we should meet for a romantic dinner. Ciao." }, yes = { "Oh, leaving already? Well, don't be a stranger, sugar. I'll be waiting.", "I suppose you're off to the other sanctums, then. If you've already been to North Sanctum, you should hit up West Sanctum. Poor Ismail could use your help." } },
		waiting = "Oh, come on. You can do much better than this. 50 #o2400004# monsters at #b#m400030500##k need to be put down.",
	},
	[25741] = {
		finish = { pages = { "Kaiser! Are you all right? I heard something noisy back there. What is going on?" }, yes = { "What? Nefarious Priests at the back of the Sanctum? Boy...I'm glad you were here.", "You've been a huge help, Kaiser. Thank you!" } },
		waiting = "Still here? I guess you just can't bear to leave...",
	},
	[25742] = {
		start = { pages = { "Everyone needs to know what just happened. Can you spread the word?" }, yes = { "Please let #p3000000# know about this. Everyone needs to be made aware." }, no = "Kaiser, I understand you are so worried about me, but the Nefarious Priests might strike elsewhere! You need to report to #p3000000# right now!" },
		finish = { pages = { "How was the Sanctum patrol?" }, yes = { "South Sanctum was attacked? Hmmm... Then we need to protect the West Sanctum. Ismail can't fight at all." } },
	},
	[25743] = {
		start = { pages = { "Kaiser, I'm worried about #m400020000#. We need to boost our defenses, but I'm working on tracking down those Nefarious Priests. Can I count on you to look after #m400020000#?" }, yes = { "Thanks. Head to #b#m400020000##k and make sure the priests and Relic are safe.", "This is an urgent matter, but don't push yourself too hard. We need you, Kaiser!" }, no = "Fine. Would you rather raise an army and run an investigation? Because I don't think things like that are in your job description." },
		finish = { pages = { "Blast it...looks like I was late to the party." }, player = true },
		waiting = "There's smashing to be done at #m400020000#! Onward!",
	},
	[25744] = {
		finish = { pages = { "This is not good. Something must have been happened at #m400020000#." }, yes = { "So, they beat us to #m400020000#? AND they took the Relic?! This is a nightmare. I'll send a medical team to the #m400020000#, but we need the Relic back." } },
		waiting = "What happened?",
	},
	[25745] = {
		start = { pages = { "I sensed the change in the energy that surrounds the Pantheon. Please calm yourself and tell me what happened." }, yes = { "The West Sanctum Relic was taken. With that gone and the East Sanctum Relic attached to #p3000013#, our Protective Shield around Pantheon is weakening.", "With only two Relics, I'm not at all sure the Protective Shield will hold. I must discuss this matter with the chief priests. Please give me a moment." }, no = "Do not keep such concerns to yourself." },
		finish = { pages = { "The priests have confirmed my fears. It is impossible to maintain the Protective Shield with only 2 Relics. When it fails, Darmoor's army can pass into Pantheon unhindered." }, yes = { "Even if we reclaim the Relic and return it to the Sanctum, it needs time to repower the Protective Shield. Therefore, we must reclaim the Relic as soon as possible! " } },
	},
	[25746] = {
		start = { pages = { "Good to have you here. Our patrol just discovered the possible entrance to the enemy hideout. By the way, what did #p3000001# tell you?\r\n#L0##b#p3000001# said we have to get that Relic back pronto.#l\n#k", "We found the hideout, so the Relic should be there too. We'll show those Nefarious Priests!" }, yes = { "Good. Come with us. While we draw their attention, you should sneak in and reclaim the Relic. Head to #b#m400010300##k and find it.", "Go there and defeat #r#o2400008# or #o2400009##k." }, no = "Is there anything more important than reclaiming the Relic?" },
		finish = { pages = { "You did it! Wonderful." }, yes = { "Yes! None can stand before my massive power. I better get this back to #p3000001#." } },
		waiting = "We don't have time for this. Go through the hidden entrance at #m400010300# and investigate the enemy hideout. Maybe #r#o2400008# or #o2400009##k has the Relic.",
	},
	[25747] = {
		start = { pages = { "Kaiser, while you're searching for the Relic, try to take out as many enemies as possible. We'll be there too, but every enemy we deal with now is one we won't have to fight later." }, yes = { "Go to the enemy base and defeat 100 #o2400007# enemies. We will take care of the rest. Get in through the hidden entrance at #m400010300#.", "Please come talk to me after you complete the mission." }, no = "Reclaiming the Relic does not eliminate the root of the problem. We need to flush out the Nefarious Priests!" },
		finish = { pages = { "Well done. It seems like there are still few remnants left, but they will be cleared soon." } },
		waiting = "Even after you ransacked the place, the enemy keeps reinforcing their base! Return and defeat about 100 #o2400007#  enemies. Remember the hidden entrance at #m400010300#.",
	},
	[25748] = {
		start = { pages = { "The traitor priests of Nova act boldly and deliberately. There must be a powerful mastermind behind the scenes. Can you look into this?" }, yes = { "While you are out beating down on the Relic thieves, find any clues you can as to the identity of the mastermind. I'm guessing you'll have to go pretty deep to get it." }, no = "I don't think wiping out these troops is going to solve our problems." },
		finish = { pages = { "Have you found anything about the enemy leader?" }, yes = { "Magnus?! We're up against Magnus? With the Protective Shield weakened? Oh, we are in trouble now. Okay, worst-case scenario time." } },
		waiting = "There is something. There has to be! Find any evidence you can and bring it back to me. Start at the hidden entrance at #m400010300#.",
	},
	[25749] = {
		start = { pages = { "I appreciate you coming, Kaiser. The knights and I are rather overwhelmed preparing for Magnus's attack. Therefore, may I ask you to do something for me?" }, yes = { "Thank you. I don't think Magnus is going to attack soon, but we need to keep an eye on the Protective Shield.", "You want to head to east first? I see. That side is the closest to Heliseum, where Magnus resides. I suppose it's a good idea to check there first." }, no = "You must be busy at the moment. Let me know when you have time." },
		finish = { pages = { "Magnus launched his attack already? Well, we're doomed." }, yes = { "This is much sooner than I expected. We're not ready..." } },
		waiting = "Why haven't you left yet? If you say you're going to head to #b#m400010200##k, do it!\n\n#b(If you've returned without clearing the Battleground Map, you need to forfeit the quest and start it again.)#k",
	},
	[25750] = {
		finish = { pages = { "Well, I've pulled together some emergency defenses. It's not much, but it's something. Just...I don't think we can buy enough time for the Protective Shield to restore." } },
		waiting = "We are just not ready yet. Please, head up to the northern boundary and hold off the Specter Patrols.\n\n#b(If you've returned without clearing the Battleground Map, you need to forfeit the quest and start it again.)#k",
	},
	[25751] = {
		finish = { pages = { "Amazing! You almost took out the whole assault force! That's the Kaiser we need." }, yes = { "I wonder...is this really all Magnus has to throw at us? They conquered Heliseum, and can't muster a stronger force than this?" } },
		waiting = "What? Why are you here? The enemy has shifted their attack to the eastern boundary. Go!\n\n#b(If you've returned without clearing the Battleground Map, you need to forfeit the quest and start it again.)#k",
	},
	[25752] = {
		finish = { pages = { "I knew it, Kaiser. You are truly outstanding." }, yes = { "Go to #p3000001# and check on the Protective Shield. The knights will handle the enemies on the southern front." } },
		waiting = "You must stop the summoning ritual! Go to the western boundary and defeat #o2400019#.\n\n#b(If you've returned without clearing the Battleground Map, you need to forfeit the quest and start it again.)#k",
	},
	[25753] = {
		finish = { pages = { "We did it! We held out until the Protective Shield came back up, and it fried all of the Specters. We've won! For now, that is." }, player = true },
	},
	[25754] = {
		start = { pages = { "You know, the Protective Shield makes an awesome weapon against Specters. If we used this as an attack, we might be able to cripple Magnus's army.", "Okay, I say we use the Protective Shield to blast Magnus's army in one shot. We just have to lure them into Pantheon. Of course, if we mess up, we're doomed, but that's a risk I'm willing to take! The big question is, should I tell the others about this plan?" }, yes = { "This all depends on the Protective Shield, so I need to talk to #b#p3000001##k." }, no = "Man...I don't know. If this doesn't work, not even my amazing powers can save us.", player = true },
		finish = { pages = { "This is a great victory, but we are still in danger. Do you have something to contribute to the battle?\r\n#L0##bI was thinking about an awesome trap...#l\n#k", "That is indeed a risky plan. However, if we prepare well and act with great care, this could turn the entire battle around. I support your plan, Kaiser." }, yes = { "We must act as though the Magic Amplifier has failed, to goad Magnus's army into invading. I will tell #p3000003# to prepare the Magic Amplifier. Please go to #p3000003#." } },
	},
	[25755] = {
		start = { pages = { "Ah, Kaiser! #p3000001# told me all about your plan. It's just crazy enough to work! Here, this is the Magic Amplifier. It runs off of Magic Pebbles near Pantheon. Would you like to take it?" }, yes = { "If this works, we'll have the perfect opportunity to counterattck into Heliseum. Of course, if we fail, we lose everything, but we can't get hung up on details! Here, take this to #p3000000#. And good luck!" }, no = "Not ready yet? I understand. After all, if you mess this up, Pantheon is done for. That's a lot of pressure, y'know." },
		finish = { pages = { "So, this plan is your doing? You're mad, Kaiser. Perhaps just mad enough to win us this battle. We're not going to win just by sitting here, are we?", "Captain Piston will take the Magic Amplifier and drop it near the summoning square. Once we lower the Protective Shield, our enemies will surely use the device to summon the rest of their army.\r\n", "This all depends on the summoners not smelling a trap. If this fails, my career's going to be shorter than my predecessors'. I'll focus on getting the Protective Shield back up in time." }, yes = { "Well, this is it. May fortune smile on Nova..." } },
		waiting = "What, you lost it? How is that possible? (If you lost the item, forfeit the quest and accept it again.)",
	},
	[25756] = {
		finish = { pages = { "Magnus...is unbelievable. I didn't expect him to hit Pantheon directly. And even under the Protective Shield, he was a terror. And his sword...that has to be the Kaiserium. The great sword of Kaiser has been corrupted. This is unacceptable.", "If Magnus is this strong...I don't know if we can retake Heliseum. Man, what a bummer." }, yes = { "Well, we still beat the stuffing out of Magnus's army. We can be proud of that." } },
		waiting = "Defeat all the remaining Elite Specters at the southern boundary.\n\n#b(If you've returned without clearing the Battleground Map, you need to forfeit the quest and start it again.)#k",
	},
	[25757] = {
		start = { pages = { "Man...this is the perfect time to party and celebrate how powerful I am. And yet...Magnus ruined all of that. How can be be so strong? How can we retake Heliseum? Is there anything I can do about this with my awesome Kaiserness?" }, yes = { "AND, Magnus has Kaiserium. That's totally unfair. How am I supposed to beat that?", "Hey, I wonder how #p3000007# is doing? He and the Angelic Buster got pretty messed up too. Maybe I should visit #b#m400020300##k and spread some Kaiser cheer." }, no = "I just can't believe he one-shotted me. That's so lame.", player = true },
		finish = { pages = { "...Kaiser." }, yes = { "......" } },
	},
	[25758] = {
		start = { pages = { "What? Go away.\r\n#L0#Um, #b#p3000016#, are you okay?#l\n#k", "Do I look okay? Do you really think I look all right!? You wanna fight?" }, yes = { "Ohhh, look at big man Kaiser! So cool! So powerful! He saved Nova, YAAAAAAAAY! And then he gets chumped by Magnus. Some bigshot hero you are." }, no = "Some Kaiser you are. Stupid tin-can jerk. Leave me alone." },
		finish = { pages = { "You beat me in that hunting match, right? That was all Kaiser's power. You couldn't do that yourself. I was always stronger than you before you got \"chosen\". Why you? Why did it have to be you? I was better...\r\n#L0#Wow, #b#p3000016#...you're pretty mad...#l\n#k", "Shut up! It's not fair! You just got lucky. You had supreme, ultimate power dumped in your lap! You don't deserve it! You've done NOTHING to deserve it!" }, yes = { "...Leave. I can't stand to talk to you anymore." } },
	},
	[25759] = {
		start = { pages = { "Kaiser, you better leave #p3000016# alone for now.\r\n#L0##b#p3000013#, are you okay?#l\n#k", "Me? This? Er, yeah! I'm fine. I just...tripped! On the stairs. Holding some knives. Clumsy me.\r\n#L0##bThat really doesn't look like something that happens by accident...#l\n#k", "Um...So, how are you? You took Magnus head-on, huh? Crazy stuff.\r\n#L0##bYeah...he beat me up pretty good, but I'm okay. Say, how did you know about that?#l\n#k", "Huh? I...y'know...heard. Stuff. You! I heard you! Talking to #p3000016#. Of course. Ha. Ha ha ha ha! Er, anyway, I guess things aren't too rosy between you and #p3000016#. Don't blame yourself, okay? You'll get Magnus next time. You're Kaiser, after all!" }, no = "Everyone has off days. Yours just tend to hurt more, I guess." },
		finish = { pages = { "You need to just laugh it off. What's the point of getting all mopey? It's hard to pound the bad guys with a frown on your face!", " Magnus went to Darmoor to power up 'cause he was weak, remember? We can do the same! We'll train hard, and beat Magnus! And then Darmoor!" }, yes = { "CHEER UP!" } },
	},
	[25760] = {
		start = { pages = { "Kaiser... Is this how you plan on using your power? Joking around with #p3000017#? You disgust me! I'm done with you, and I'm done with the Heliseum Protector Vanguard. It was a worthless group in the end." }, yes = { "I'm done here. I have no future here in #m400000000#! I...I want to be more powerful. Strength is all that matters to me!" }, no = "Enough of this childishness." },
		finish = { pages = { "I'm leaving." }, yes = { "And I will become more powerful than you." } },
	},
	[25761] = {
		start = { pages = { "Kaiser... Are you going to let #p3000016# leave? Is that the end of our team?", "No! I won't let things end like this! We can still stop #p3000016#. I think he went north!" } },
		finish = { pages = { "Oh, no...he's already left the Protective Shield.\r\n#L0##bWe can only hope that #p3000016# returns safely one day.#l\n#k", "Yeah. #p3000016# will return. We should work just as hard!" } },
	},
	[25762] = {
		start = { pages = { "Ah, Kaiser. I have an important announcement, so listen carefully. As you already know, Magnus's army was decimated in the battle at Pantheon. Based on this, the Heliseum Council has decided to advance on Tyrant's Castle at our capital of Heliseum. This is our big chance to retake our capital, and we have a specific task for you in this." }, yes = { "Good. If you indeed call yourself Kaiser, you must act the part. Your task will be to gather allies to aid us. While Magnus may be a conquerable foe, Darmoor may very well not be.", "We have decided to look far and wide for new allies, and you will be traveling farther than anyone before. You know about the Interdimensional Portal at Pantheon, yes? This is one of the doorways to other worlds left when Darmoor sealed Chronica, the Transcendent of Time. We sealed the portal then, as we did not know where it led.", "But now, we think the risk is worth taking. We have decided to send you through the portal to find new allies. However, it cannot be denied that you are far weaker than the previous Kaiser. We expect you to hone your skills as you explore the new world we send you to.", "You and the Angelic Buster will take the portal and proceed with the mission. However, we must break the seal first. I have already ordered #p3000001# to work on this. You are to go see #p3000001# immediately." }, no = "You call yourself Kaiser, and yet you refuse to serve Nova? Disgraceful." },
		finish = { pages = { "Kaiser. I have heard of your mission from the Council. You will be departing with the Angelic Buster?" }, yes = { "You are hear to break the seal on the portal, but such things must not be rushed. Do not let the war-hungry Council push you into action." } },
	},
	[25763] = {
		finish = { pages = { "I've heard about your mission. And that #p3000013# is joining you in this. I'm rather worried about her." }, yes = { "I am preparing the catalysts to break that seal and reactivate the portal. Let me finish up, and we'll talk about what you need to do." } },
	},
	[25764] = {
		start = { pages = { "Just like last time, I don't have enough materials. I really need to keep more stuff on hand. Would you help me?" }, yes = { "Great. In order to break the seal, we need to remove the magic power that was put into it. For that, we need lots of #t4033346#. We don't keep Anti-Magic Stones at the temple, so go to #m400030400# to defeat #o2400013# monsters and bring back 50 #t4033346# items." }, no = "Hmm. I thought you came here to help me." },
		finish = { pages = { "This should be enough. Thank you." }, yes = { "Excellent! We're almost ready to break the seal. Now, we only have to reactivate the Interdimensional Portal." } },
		waiting = "We still do not have enough Anti-Magic Stones. Go to #m400030400# to defeat #o2400013# monsters and bring back 50 #t4033346# items.",
	},
	[25765] = {
		start = { pages = { "Oh, come on. We're so close! Help me out." }, yes = { "Now, to reactivate the Interdimensional Portal, we need lots of Magic Stones. However, we used up all of our Magic Stones during the last battle to create the Magic Amplifier. Defeat #o2400014# at #m400010400# and bring back 50 #t4033345# items." }, no = "If you're busy, finish up and come back. I want to get this done!" },
		finish = { pages = { "I think this is enough to make the catalyst. Thank you." }, yes = { "That should be all I need from you. Prepare for your trip while I make ready to open the portal." } },
		waiting = "Where are the stones? Defeat #o2400014# at #m400010400# and bring back 50 #t4033345# items.",
	},
	[25766] = {
		start = { pages = { "Kaiser... Before you enter the Interdimensional Portal, I want to tell you something." }, yes = { "It is true that the decision of the Council is more than what we can handle. However, all the people of Nova want to free Tyrant's Castle and retake Heliseum. Our hope lies with you. If you can find the Transcendent and use their power, we may have a chance.", "And...let me give you one additional mission. Bring any unique materials that you find from that world to #p3000003#. It will help us to understand that world.", "The Angelic Buster? She already left, actually. I hope she'll be okay...and you, as well." }, no = "All right, then. Please come see me after you are done with your tasks." },
		finish = { pages = { "Everything is ready. Let's go!" }, yes = { "This is going to be awesome...I hope." }, player = true },
	},
	[25788] = {
		start = { pages = { "Uhhh...I'm so stiff. How long was I out? When was the last time I beat something up?" }, yes = { "I'll warm up on 30 #r#o2400000##k monsters. They squish good. I think #o2400000# appears at #m400010100# or #m400020100#." }, no = "Ugh, I can't just sit here. I need to crush something.", player = true },
		finish = { pages = { "Ha! This is nothing. I'm awesome." }, yes = { "Okay, I'm back on my game. I should find Tear." }, player = true },
		waiting = "Did I beat 30 #r#o2400000##k monsters yet? I'm not great with numebrs, but I don't think so. Gonna beat more #o2400000# things at  #m400010100# or #m400020100#.",
	},
	[25809] = {
		start = { pages = { "Oh, I remember who needs help." }, yes = { "Go and visit #b#p3000000##k at Pantheon Community Hall. I'm sure he'll have SOMETHING for you to do, Kaiser." }, no = "Didn't you ask about help in the first place?" },
		finish = { pages = { "Oh, hello Kaiser. How's your training going? Wait, are you here to help out?" }, yes = { "I'm sure I've got something you can help with. Give me a minute to get everything sorted." } },
	},
	[25810] = {
		start = { pages = { "With 2 of the 4 relics gone, I have no idea what will happen to the Protective Shield. #p3000001# better hear about this." }, yes = { "Inform #b#p3000001##k of this as soon as possible. When you're done there, come back. I have a line on the Nefarious Priests." }, no = "This is urgent. We must tell #b#p3000001##k about this as soon as possible." },
		finish = { pages = { "I'm glad you're back, Kaiser. Are you okay? You look...anxious." } },
		waiting = "This is urgent. We must tell #b#p3000001##k about this as soon as possible.",
	},
	[25811] = {
		start = { pages = { "#b#p3000000##k finally found something on the Nefarious Priests. I better go see what's what." }, yes = { "Please hurry, Kaiser." }, no = "You must do this now, Kaiser. I don't need to hear no." },
		finish = { pages = { "Did you report to #b#p3000001##k?" } },
		waiting = "Please go to #b#p1300004##k right away.",
	},
	[25839] = {
		start = { pages = { "This Soul Battery stuff is awesome! I bet I could pick up a tree! Or blow one up. Wait! No. Trees give me air. I should help them. I should help everybody!" }, yes = { "Best catchphrase ever? Check! Who should I try it out on? Kaiser? #p3000000#? He works pretty hard. Maybe he needs my help." }, no = "First, I should practice my catchphrase... Lovely Angel, Dress Up!", player = true },
		finish = { pages = { "Whoa. You're really cu-- Uh, who are you?\r\n#L0##b(People don't recognize my in my new outfit! Hehehe!)\n I... am Angelic Buster! Champion of the little people, and also some big people! #l\n#k", "Oh, wow, well, um, I'm on duty, but if you wanna maybe get dinner later..." }, yes = { "You want to work for me? Oh! Oh...\n\nI think I can maybe find something where you wouldn't get your pretty dress dirty." } },
		waiting = "Should I help #p3000000#? I better go to #m400000000#!",
	},
	[25840] = {
		start = { pages = { "I think I found something. It's just right for a delicate flower like yourself. Are you interested?" }, yes = { "We have a little #o2400000# problem around #m400000000#. There are about 30 too many. That is, I mean, if you can handle that. I know it might be scary.", "All right, well you can go over to the #m400010100# or the #m400020100#." }, no = "You're right, I don't want you to get hurt. I'd feel terrible and the paperwork would be a mess. So about that date..." },
		finish = { pages = { "H-hey! You're back! Are you okay? I was just standing here, being official, giving orders. My job's pretty tough, but I can handle it... \r\n#L0##bI'm not a wimp! That was easy. You got anything else that needs busting up? #l\n#k", "Not right now, but I think we'll be seeing a lot of each other, Angelic Buster. I hope..." }, yes = { "Good job. I'll give you a call sometime? Would that be okay?" } },
		waiting = "There's a cute little monster called a #o2400000# that wanders around the #m400010100# and the #m400020100#. Can you maybe beat 30 of them? I know that's a lot...",
	},
	[25841] = {
		start = { pages = { "Whoa, are you Angelic Buster?! I heard some of the guys saying how pretty you were... but wow. \r\n#L0##b(Ugh, this stupid outfit...)\nI sure am, person that I have never met! Do you need my assistancing? May I assistinate you?#l\n#k", "Hahahahaha! Those aren't words! You're just as dumb as my friend Tear! Oh, sorry, sorry. Look, you can totally help me out. Do you want to?" }, yes = { "Have you ever seen a #o2400003#? They're all over the #m400030300#. The captains want me to get rid of some of them." }, no = "Oh, come on! I was kidding! You're WAY cuter than Tear." },
		finish = { pages = { "Wow! You're really great! You're so cool! \r\n#L0##b(Veldie's acting funny...)\nUh, it was nothing. Not for a hero like me!#l\n#k", "Thanks for your help. You... uh... want to get a coffee after this?" }, yes = { "Let ME do something for you next time, okay?" } },
		waiting = "Have you ever seen a #o2400003#? They're all over the #m400030300#. The captains want me to get rid of some of them.",
	},
} :: { [number]: Talk }

-- The sides Say.img leaves empty, written from the quests' QuestInfo text
local written: { [number]: Talk } = {
	[25721] = {
		finish = {
			pages = {
				"Kaiser is the guardian of Nova. When a Kaiser falls, his power and his memories pass on to the next one. That is why you awoke as you did.",
				"Our world is called Grandis. Darmoor sealed Chronica, the Transcendent of Time, and his army took Heliseum, our capital. Magnus leads that army now.",
				"Those of us who escaped came here to Pantheon. The four Nova Relics in the sanctums keep a Protective Shield around the town.",
				"You are not yet as strong as the Kaiser before you, but that power is yours to grow. Learn to use it, and Nova will follow you.",
			},
		},
	},
	[25723] = {
		finish = {
			pages = { "Looks like I'm comfortable with the Dragon Link now. So...what kind of limits does this Nova Essence have?" },
			player = true,
		},
	},
	[25724] = {
		finish = {
			pages = {
				"As I filled up the Morph Gauge, my appearance changed a little, but I didn't feel any stronger. Maybe I need to train more?",
				"When the #bMorph Gauge#k is full, my power changes. I should keep an eye on it.\r\n#v03800328#",
			},
			player = true,
		},
	},
	[25735] = {
		start = {
			pages = {
				"Hold on... I sense an evil aura. Where is it coming from?",
				"I should track it down right now. #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "This way. It's close..." },
			no = "Maybe it was nothing... No, I'd better check it out soon.",
			player = true,
		},
	},
	[25741] = {
		start = {
			pages = {
				"That evil aura again... The Nefarious Priests must be nearby!",
				"They're gathered at the back of South Sanctum. Should I stop them? #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "Nefariousness shall not go unpunished!" },
			no = "I'll take care of them soon. Very soon.",
			player = true,
		},
	},
	[25744] = {
		start = {
			pages = {
				"Too late... The priests and the relic are gone. I have to focus and track down their evil aura.",
				"Should I follow the aura and reclaim the relic? #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "There! The aura goes this way." },
			no = "I need a moment to focus first.",
			player = true,
		},
	},
	[25750] = {
		start = {
			pages = {
				"The patrol reports that Specters have passed the northern Protective Shield. We need time to strengthen our defenses.",
				"Can you buy us that time? Defeat all the Guerrilla Specters at the northern boundary. #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "I'll send you to the northern boundary at once. Hold them off!" },
			no = "We are just not ready yet. Please, think it over quickly.",
		},
	},
	[25751] = {
		start = {
			pages = {
				"The main Specter force has launched its attack on the eastern boundary!",
				"Stop them by defeating all the weakened Specter Shield Soldiers and Weakened Warrior Specters. Can you do it? #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "Go! I'll send you to the eastern boundary." },
			no = "If you don't go, who will?",
		},
	},
	[25752] = {
		start = {
			pages = {
				"Oh no! The eastern attack was just bait! The enemies on the western front are summoning their main force.",
				"It's all over if they finish! Stop the ritual by defeating the #o2400019#s at the western boundary. #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "I'll send you to the western boundary. Hurry!" },
			no = "There's no time to waste, Kaiser!",
		},
	},
	[25753] = {
		start = {
			pages = {
				"The Protective Shield is almost restored. Just a little longer, and it will be up again.",
				"Head south and defeat all the Specters on the battlefield until it is. #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "I will send you south. Hold on until the shield returns." },
			no = "The shield needs time, and only you can buy it.",
		},
	},
	[25756] = {
		start = {
			pages = {
				"The plan worked! The weak Specters are down, but the stronger ones are still kicking inside the Protective Shield.",
				"Defeat all the remaining Elite Specters at the southern boundary. #b(If you fail, you can forfeit the quest and start it again.)#k",
			},
			yes = { "I'll send you to the southern boundary. Finish them!" },
			no = "We can't celebrate until they're gone.",
		},
	},
	[25763] = {
		start = {
			pages = {
				"So the Council wants the Interdimensional Portal opened. Breaking its seal is delicate work.",
				"I have explained the process to #p3000003#. He will need your help. Will you go see him?",
			},
			yes = { "#b#p3000003##k is at #b#m400000001##k." },
			no = "Do not let the Council rush you, but do not keep #p3000003# waiting.",
		},
	},
}

for id, extra in written do
	local talk = pantheon.talk[id]
	if talk == nil then
		pantheon.talk[id] = extra
	else
		talk.start = talk.start or extra.start
		talk.finish = talk.finish or extra.finish
	end
end

-- The Shade's two Pantheon steps, Quest.wz Say.img page for page
pantheon.talk[38029] = {
	start = {
		pages = { "This is Pantheon. It's so different from Fox Point Village. Novas, and the descendants of dragons? Reminds me of Afrien... I should go talk to Cartalion. " },
		yes = { "He said to look for a Nova with horns like knobs. " },
		no = "...Or maybe I should take a look around first.",
		player = true,
	},
	finish = {
		pages = { "Are you from Maple World? Use the travel guide if you have questions. " },
		yes = { "Tumbleweed... Wait, do you mean that fox person? Where is he?! He's under arrest for crimes against barbecue and pub tabs!" },
	},
}
pantheon.talk[38030] = {
	start = {
		pages = {
			"Alright, deep breath... My apologies. That cunning fox... I just get so angry when I think about him. He seemed so clever and friendly... We had so many drinks... And then I woke up alone on a pile of hot wings with a tab bigger than my pension.",
			"Anyway, you wanted to know about Maple World? Did you not come from there...?",
			"Ah, you must be one of those sad souls that is terrible with directions. The Interdimensional Portal to Maple World is in the Great Temple on the left. You might want to pin a reminder on your shirt next time, friend.",
		},
		yes = { "I hope you enjoyed your time in Grandis. And tell Tumbleweed his days are numbered. Take care! " },
		no = "By all means, enjoy the sights of Pantheon while you're here. The endless siege hasn't done us any favors, but I still think it's a great place to live. ",
	},
	waiting = "The Interdimensional Portal to Maple World is in the Great Temple on the left. ",
}

local kRoomText = "Make some room in your inventory and talk to me again."
local kNotNowText = "Come back when you're ready."

-- The fields of the binding's DialogOptions
type Dialog = { noEsc: boolean?, playerSpeaks: boolean?, flip: boolean?, boxChat: boolean?, color: number? }

local function dialog(player: boolean?, scene: boolean?): Dialog
	return { playerSpeaks = player, noEsc = scene }
end

-- A page with #L items is a one-choice menu, as in the quest window
local function showPages(npc: Npc, pages: { string }, player: boolean?, scene: boolean?)
	local options = dialog(player, scene)
	for _, page in pages do
		if string.find(page, "#L", 1, true) ~= nil then
			npc:askMenuText(page, options)
		else
			npc:sayNext(page, options)
		end
	end
end

-- The lines after the act: Next on each, OK on the last
local function closeWith(npc: Npc, lines: { string }?, player: boolean?, scene: boolean?)
	if lines == nil then
		return
	end
	local options = dialog(player, scene)
	for index, line in lines do
		if index < #lines then
			npc:sayNext(line, options)
		else
			npc:sayOk(line, options)
		end
	end
end

function pantheon.waiting(questId: number): string?
	local talk = pantheon.talk[questId]
	return if talk ~= nil then talk.waiting else nil
end

-- The quest window's offer as a talk: pages, accept, start, answer
function pantheon.offer(npc: Npc, quest: Quest, scene: boolean?): boolean
	local talk = pantheon.talk[quest.id]
	local side = if talk ~= nil then talk.start else nil
	if side == nil or #side.pages == 0 then
		if not quest:start() then
			npc:sayOk(kRoomText)
			return false
		end
		return true
	end
	local pages = side.pages
	local leading: { string } = {}
	for index = 1, #pages - 1 do
		table.insert(leading, pages[index])
	end
	showPages(npc, leading, side.player, scene)
	if not npc:askAccept(pages[#pages], dialog(side.player, scene)) then
		npc:sayOk(side.no or kNotNowText, dialog(side.player, scene))
		return false
	end
	if not quest:start() then
		npc:sayOk(kRoomText)
		return false
	end
	closeWith(npc, side.yes, side.player, scene)
	return true
end

-- The quest window's end as a talk: the pages, the act, then the closing lines
function pantheon.finish(npc: Npc, quest: Quest, scene: boolean?): boolean
	local talk = pantheon.talk[quest.id]
	local side = if talk ~= nil then talk.finish else nil
	if side ~= nil then
		showPages(npc, side.pages, side.player, scene)
	end
	if not quest:complete() then
		npc:sayOk(kRoomText)
		return false
	end
	if side ~= nil then
		closeWith(npc, side.yes, side.player, scene)
	end
	return true
end

export type Handler = (npc: Npc, user: User, quest: Quest) -> ()

export type Step = {
	quest: number,
	start: Handler?,
	finish: Handler?,
	-- While started and its end demand is not met, before the waiting line
	started: Handler?,
	waiting: string?,
}

function pantheon.offerQuest(npc: Npc, user: User, quest: Quest)
	pantheon.offer(npc, quest)
end

function pantheon.finishQuest(npc: Npc, user: User, quest: Quest)
	pantheon.finish(npc, quest)
end

-- A window quest this NPC ends: the player's start, then the end
function pantheon.offerAndFinish(npc: Npc, user: User, quest: Quest)
	if not pantheon.offer(npc, quest) then
		return
	end
	local started = user:quest(quest.id)
	if started:canComplete(npc.id) then
		pantheon.finish(npc, started)
	end
end

-- Runs the first step this NPC can start or end. False when none applies
function pantheon.runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		local state = quest.state
		local start = step.start
		if state == pantheon.kNotStarted and start ~= nil and quest:canStart(npc.id) then
			start(npc, user, quest)
			return true
		end
		if state == pantheon.kStarted then
			local finishStep = step.finish
			if finishStep ~= nil and quest:canComplete(npc.id) then
				finishStep(npc, user, quest)
				return true
			end
			local started = step.started
			if started ~= nil then
				started(npc, user, quest)
				return true
			end
			local waiting = step.waiting
			if waiting ~= nil then
				npc:sayOk(waiting)
				return true
			end
		end
	end
	return false
end

-- A step's battle is won: its record is set, or its item is held
function pantheon.isDone(user: User, questId: number): boolean
	local entry = pantheon.instanced[questId]
	if entry == nil then
		return false
	end
	local record = entry.record
	if record ~= nil and user:quest(record).record == pantheon.kCleared then
		return true
	end
	local item = entry.item
	return item ~= nil and user:hasItem(item)
end

function pantheon.enterInstance(user: User, questId: number)
	local entry = pantheon.instanced[questId]
	if entry ~= nil then
		user:createInstance(entry.event, entry.field)
	end
end

-- A started step whose battle was left before its clear: the way back in
function pantheon.reenter(npc: Npc, user: User, quest: Quest)
	if pantheon.isDone(user, quest.id) then
		npc:sayOk(pantheon.waiting(quest.id) or kNotNowText)
		return
	end
	if npc:askYesNo(`You haven't finished #b#y{quest.id}##k yet. Do you want to go back now?\r\n#b(You can also forfeit the quest and start it again.)#k`) then
		pantheon.enterInstance(user, quest.id)
	end
	npc:sayOk(kNotNowText)
end

-- An instanced step's start: the offer and battle, or the way back
function pantheon.startInstanced(npc: Npc, user: User, quest: Quest)
	if user:questState(quest.id) ~= pantheon.kNotStarted then
		pantheon.reenter(npc, user, quest)
		return
	end
	if pantheon.offer(npc, quest) then
		pantheon.enterInstance(user, quest.id)
	end
end

-- A battle's clear: record and item, false when the item does not fit
function pantheon.recordClear(user: User, questId: number): boolean
	local entry = pantheon.instanced[questId]
	if entry == nil or user:questState(questId) ~= pantheon.kStarted then
		return true
	end
	local record = entry.record
	if record ~= nil then
		user:quest(record):setRecord(pantheon.kCleared)
	end
	local item = entry.item
	if item ~= nil and not user:hasItem(item) and not user:gainItem(item) then
		user:message("Make room in your Etc inventory, then try again.")
		return false
	end
	return true
end

-- A step field entered by a plain warp: into a private copy, or out
function pantheon.enterStepField(user: User, field: Field, questId: number, ready: boolean?)
	if user.instanceId ~= pantheon.kSharedInstance then
		return
	end
	local entry = pantheon.instanced[questId]
	local canEnter = if ready ~= nil then ready else not pantheon.isDone(user, questId)
	if entry ~= nil and user:questState(questId) == pantheon.kStarted and canEnter then
		user:createInstance(entry.event, entry.field)
	end
	user:warp(field.forcedReturn)
end

-- An NPC spawned for a scene, once per field copy
function pantheon.sceneNpc(field: Field, templateId: number, x: number, y: number, flip: boolean?): number
	local objectId = field:findNpc(templateId)
	if objectId == 0 then
		objectId = field:spawnNpc(templateId, x, y, { flip = flip })
	end
	return objectId
end

export type Spawn = {
	mob: number,
	x: number,
	count: number?,
}

export type Battle = {
	quest: number,
	-- A y above the floor: each mob drops to the foothold under it
	y: number,
	waves: { { Spawn } },
	objective: string,
	cleared: string,
	-- Where the user goes after the last wave, by default the same field
	clearField: number?,
	-- Seconds left in the instance after the clear
	leaveSeconds: number?,
}

export type BattleConfig = {
	fields: { number },
	returnField: number,
	timeLimit: number,
	-- By the field each battle is fought in, the instance's entry field
	battles: { [number]: Battle },
}

-- The pause between one wave's last kill and the next wave
local kWaveSeconds = 3
-- The pause between the last kill and the move to the clear field
local kClearSeconds = 2
local kLeaveSeconds = 15

local function spawnWave(instance: Instance, fieldId: number, battle: Battle, wave: number)
	local spawns = battle.waves[wave]
	if spawns == nil then
		return
	end
	for _, spawn in spawns do
		instance:spawnMobs(fieldId, spawn.mob, spawn.x, battle.y, spawn.count or 1)
	end
end

-- A solo battle by state.phase: fighting, between, clearing, cleared, rewarded
function pantheon.battleEvent(config: BattleConfig)
	return {
		fields = config.fields,
		returnField = config.returnField,
		timeLimit = config.timeLimit,
		onEnter = function(instance: Instance, user: User, fieldId: number)
			local state = instance.state
			if state.phase == nil then
				local battle = config.battles[fieldId]
				if battle == nil then
					return
				end
				state.battle = fieldId
				state.wave = 1
				state.phase = "fighting"
				spawnWave(instance, fieldId, battle, 1)
				user:progressMessage(battle.objective)
				return
			end
			if state.phase ~= "cleared" then
				return
			end
			local battle = config.battles[state.battle]
			if battle == nil or fieldId ~= (battle.clearField or state.battle) then
				return
			end
			if pantheon.recordClear(user, battle.quest) then
				state.phase = "rewarded"
				user:progressMessage(battle.cleared)
				instance:setTimeLimit(battle.leaveSeconds or kLeaveSeconds)
			end
		end,
		onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
			local state = instance.state
			if state.phase ~= "fighting" or state.battle ~= fieldId then
				return
			end
			if instance:mobCount(fieldId) > 0 then
				return
			end
			local battle = config.battles[fieldId]
			if battle == nil then
				return
			end
			if battle.waves[state.wave + 1] ~= nil then
				state.phase = "between"
				instance:setTimer("wave", kWaveSeconds)
			else
				state.phase = "clearing"
				instance:setTimer("cleared", kClearSeconds)
			end
		end,
		onTimer = function(instance: Instance, name: string)
			local state = instance.state
			local battle = config.battles[state.battle or 0]
			if battle == nil then
				return
			end
			if name == "wave" and state.phase == "between" then
				state.wave += 1
				state.phase = "fighting"
				spawnWave(instance, state.battle, battle, state.wave)
			elseif name == "cleared" and state.phase == "clearing" then
				state.phase = "cleared"
				local target = battle.clearField or state.battle
				for _, characterId in instance:members() do
					instance:warp(characterId, target)
				end
			end
		end,
	}
end

local cartalionSteps: { Step } = {
	{ quest = 25809, finish = pantheon.finishQuest },
	{ quest = 25732, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25732) },
	{ quest = 25733, start = pantheon.offerQuest, finish = pantheon.finishQuest },
	{ quest = 25734, start = pantheon.offerQuest, waiting = "#p3000001# is in Pantheon. Go on already!" },
	{ quest = 25736, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{
		quest = 25737,
		start = pantheon.offerQuest,
		waiting = "You know that #b#m400040000##k is located on the north side of #m400000000#, right? Go see #p3000004#, the head priest there.",
	},
	{ quest = 25742, finish = pantheon.finishQuest },
	{ quest = 25743, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25743) },
	{ quest = 25744, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25810, start = pantheon.offerQuest, waiting = pantheon.waiting(25810) },
	{ quest = 25811, finish = pantheon.finishQuest },
	{ quest = 25746, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25746) },
	{ quest = 25747, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25747) },
	{ quest = 25748, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25748) },
	{ quest = 25749, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25750, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25751, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25752, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25755, finish = pantheon.finishQuest, waiting = pantheon.waiting(25755) },
	{ quest = 25756, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25766, start = pantheon.offerQuest, waiting = "The #bInterdimensional Portal#k is in #b#m400000001##k. Good luck, Kaiser." },
	{ quest = 25839, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{ quest = 25840, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25840) },
}

-- The Shade's 38029 end and 38030 start, after the Pantheon Return Scroll
local shadeSteps: { Step } = {
	{ quest = 38029, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{ quest = 38030, start = pantheon.offerQuest, waiting = pantheon.waiting(38030) },
}

-- Cartalion (3000000) in Pantheon
function pantheon.cartalion(npc: Npc, user: User)
	if shade.isShade(user) and pantheon.runSteps(npc, user, shadeSteps) then
		return
	end
	if not pantheon.runSteps(npc, user, cartalionSteps) then
		npc:sayOk("I will protect Pantheon.")
	end
end

-- q25721e: Fenelle's account of Kaiser and Grandis
function pantheon.finishLore(npc: Npc, user: User, quest: Quest)
	pantheon.finish(npc, quest)
end

-- q25723e / q25724e: the Morph Gauge's QuestEx 25700 counts are met
function pantheon.finishPractice(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk(pantheon.waiting(quest.id) or kNotNowText, dialog(true))
		return
	end
	pantheon.finish(npc, quest)
end

-- 25734's end at Fenelle, then the evil aura of 25735 as the player leaves
local function finishAdvice(npc: Npc, user: User, quest: Quest)
	if not pantheon.finish(npc, quest) then
		return
	end
	local evilAuras = user:quest(pantheon.quest.evilAuras)
	if evilAuras:canStart() then
		pantheon.startInstanced(npc, user, evilAuras)
	end
end

local fenelleSteps: { Step } = {
	{ quest = 25720, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{ quest = 25721, start = pantheon.offerQuest, finish = pantheon.finishLore },
	{ quest = 25722, start = pantheon.offerQuest, finish = pantheon.finishQuest },
	{ quest = 25788, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25788) },
	{ quest = 25723, start = pantheon.offerQuest, finish = pantheon.finishPractice, waiting = pantheon.waiting(25723) },
	{ quest = 25724, start = pantheon.offerQuest, finish = pantheon.finishPractice, waiting = pantheon.waiting(25724) },
	{ quest = 25734, finish = finishAdvice },
	{ quest = 25735, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25810, finish = pantheon.finishQuest },
	{ quest = 25745, start = pantheon.offerQuest, finish = pantheon.finishQuest },
	{ quest = 25811, start = pantheon.offerQuest, waiting = "Please hurry, Kaiser. #p3000000# is in #m400000000#." },
	{ quest = 25753, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25754, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{ quest = 25762, finish = pantheon.finishQuest },
	{ quest = 25763, start = pantheon.offerQuest, waiting = "#p3000003# is at Pantheon Interior." },
}

-- Fenelle (3000001) in the Great Temple Interior
function pantheon.fenelle(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, fenelleSteps) then
		npc:sayOk("I'm Fenelle, high priestess of Pantheon.")
	end
end

local beldarSteps: { Step } = {
	{ quest = 25762, start = pantheon.offerQuest, waiting = "Do not waste our time! Go see #p3000001# immediately." },
}

-- Beldar (3000002) in Pantheon
function pantheon.beldar(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, beldarSteps) then
		npc:sayOk("Heliseum must be reclaimed.")
	end
end

local kylanSteps: { Step } = {
	{ quest = 25730, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{ quest = 25731, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25731) },
	{ quest = 25809, start = pantheon.offerQuest, waiting = "Where was #b#p3000000##k again? Pantheon Community Hall? Sounds about right." },
	{ quest = 25755, start = pantheon.offerQuest, waiting = "Take the Magic Amplifier to #p3000000# at Pantheon." },
	{ quest = 25763, finish = pantheon.finishQuest },
	{ quest = 25764, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25764) },
	{ quest = 25765, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25765) },
}

-- Kylan (3000003) in the Great Temple Interior
function pantheon.kylan(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, kylanSteps) then
		npc:sayOk("I'm Kylan. I work as a priest in Pantheon.")
	end
end

local anorSteps: { Step } = {
	{ quest = 25737, finish = pantheon.finishQuest },
	{ quest = 25738, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25738) },
	{ quest = 25739, start = pantheon.offerQuest, waiting = "#p3000005# is at #m400030000#. Go on, hurry." },
}

-- Anor (3000004) in North Sanctum
function pantheon.anor(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, anorSteps) then
		npc:sayOk("Hey, where's the party at?")
	end
end

local christinaSteps: { Step } = {
	{ quest = 25739, finish = pantheon.finishQuest },
	{ quest = 25740, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25740) },
	{ quest = 25741, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
	{ quest = 25742, start = pantheon.offerQuest, waiting = "I know you're worried about me, but we have our responsibilites! Please go see #p3000000#." },
}

-- Christina (3000005) in South Sanctum
function pantheon.christina(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, christinaSteps) then
		npc:sayOk("I wonder where my hero is.")
	end
end

local velderothSteps: { Step } = {
	{ quest = 25725, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{
		quest = 25726,
		start = pantheon.offerQuest,
		waiting = "Did becoming Kaiser fry your brain? You don't know where is #b#m400020300##k? Go west from #b#m400000000##k. It's easy.",
	},
	{ quest = 25841, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25841) },
}

-- Velderoth (3000007) in Pantheon
function pantheon.velderoth(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, velderothSteps) then
		npc:sayOk("Better get back to training...")
	end
end

local tearSteps: { Step } = {
	{ quest = 25726, finish = pantheon.finishQuest },
	{ quest = 25727, start = pantheon.offerAndFinish, finish = pantheon.finishQuest, waiting = pantheon.waiting(25727) },
	{ quest = 25728, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25728) },
}

-- Tear (3000013) in the Heliseum Hideout
function pantheon.tear(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, tearSteps) then
		npc:sayOk("I never get to have fun.")
	end
end

local velderothRivalSteps: { Step } = {
	{ quest = 25729, start = pantheon.offerQuest, finish = pantheon.finishQuest, waiting = pantheon.waiting(25729) },
}

-- Velderoth (3000014) in the Heliseum Hideout, the hunting match of 25729
function pantheon.velderothRival(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, velderothRivalSteps) then
		npc:sayOk("I must get stronger.")
	end
end

local velderothBitterSteps: { Step } = {
	{ quest = 25757, start = pantheon.offerAndFinish, finish = pantheon.finishQuest },
	{ quest = 25758, start = pantheon.offerQuest, finish = pantheon.finishQuest },
	{ quest = 25760, start = pantheon.offerQuest, finish = pantheon.finishQuest },
}

-- Velderoth (3000016) in the Heliseum Hideout after Magnus's attack
function pantheon.velderothBitter(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, velderothBitterSteps) then
		npc:sayOk("I don't want to talk right now.")
	end
end

local tearHurtSteps: { Step } = {
	{ quest = 25759, start = pantheon.offerQuest, finish = pantheon.finishQuest },
	{ quest = 25761, start = pantheon.startInstanced, finish = pantheon.finishQuest, started = pantheon.reenter },
}

-- Tear (3000017) in the Heliseum Hideout after Magnus's attack
function pantheon.tearHurt(npc: Npc, user: User)
	if not pantheon.runSteps(npc, user, tearHurtSteps) then
		npc:sayOk("Just gotta grit your teeth and be strong!")
	end
end

-- q25766e: the end of A World Apart! and the trip to Maple World
function pantheon.finishWorldApart(npc: Npc, user: User, quest: Quest)
	if not pantheon.finish(npc, quest) then
		return
	end
	user:warp(pantheon.field.kerningSquareLobby)
end

-- The towns the Interdimensional Portal opens on once the Kaiser has crossed
local mapleTowns = { 100000000, 101000000, 102000000, 103000000, 104000000, 103040000 }

-- The Interdimensional Portal (3000012, Npc.wz pantheonMapleGate)
function pantheon.mapleGate(npc: Npc, user: User)
	local worldApart = user:quest(pantheon.quest.worldApart)
	if worldApart.state == pantheon.kStarted then
		pantheon.finishWorldApart(npc, user, worldApart)
		return
	end
	if kaiser.isKaiser(user) and worldApart.state ~= pantheon.kCompleted then
		npc:sayOk("The Interdimensional Portal is sealed.")
		return
	end
	local names: { string } = {}
	for _, town in mapleTowns do
		table.insert(names, `#m{town}#`)
	end
	local choice = npc:askMenu("The Interdimensional Portal leads to Maple World. Where would you like to go?", names)
	local town = mapleTowns[choice + 1]
	if town == nil then
		return
	end
	user:warp(town)
end

return pantheon
