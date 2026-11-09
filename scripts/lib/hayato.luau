--!strict
-- The Hayato line: ids of the prologue, the Sengoku story and the advancements, and the shared helpers
local direction = require("lib/direction")
local sengoku = require("lib/sengoku")

local hayato = {}

hayato.kNotStarted = sengoku.kNotStarted
hayato.kStarted = sengoku.kStarted
hayato.kCompleted = sengoku.kCompleted
hayato.kSharedInstance = sengoku.kSharedInstance

hayato.job = {
	hayatoJr = sengoku.job.hayatoJr,
	hayato1 = sengoku.job.hayato1,
	hayato2 = sengoku.job.hayato2,
	hayato3 = sengoku.job.hayato3,
	hayato4 = sengoku.job.hayato4,
}

-- The level Quest.wz 57102 asks for, which the prologue ends at
hayato.kFirstJobLevel = 10
-- The level Quest.wz 57162 asks for
hayato.kSecondJobLevel = 30

hayato.quest = {
	-- Npc.wz conditions show the Hayato cast once this record-only id is complete
	marker = 57101,
	strangerInAStrangeLand = 57102,
	pickingUpThePieces = 57103,
	theNewBase = 57104,
	powerless = 57105,
	adaptation1 = 57106,
	adaptation2 = 57107,
	adaptation3 = 57108,
	darkTimes = 57109,
	counterintelligence = 57110,
	searchForTakeda1 = 57111,
	searchForTakeda2 = 57112,
	cuttingASwath = 57113,
	tigerDaimyou = 57114,
	samuraiSkirmish1 = 57115,
	samuraiSkirmish2 = 57118,
	foxTailMystery = 57119,
	pickingUpThePieces2 = 57120,
	findingNewStrength = 57121,
	firstContact = 57122,
	victoriaOrBust = 57123,
	grendel = 57128,
	touchOfChaos = 57129,
	callOfAthena = 57130,
	vastUnknown = 57131,
	fortunateMeeting = 57132,
	touchOfOda1 = 57133,
	fullReport = 57137,
	returnOrders = 57138,
	anEyeOnHonnouji = 57139,
	honnoujiInfiltration1 = 57140,
	-- Its own record "1" once Sakuno is rescued, the infoex value its end demand reads
	honnoujiInfiltration2 = 57141,
	internalAffairs = 57143,
	mapleAdjustmentPeriod = 57162,
}

-- QR 57141 once Sakuno is rescued
hayato.sakunoRescued = "1"

hayato.field = {
	easternWall = 807100000,
	easternWallClimb = 807100011,
	easternGrounds = 807100001,
	easternGroundsGate = 807100002,
	courtyard = 807100003,
	templePlaza = 807100004,
	abandonedHideout = 910600100,
	puppeteersCave = 807050000,
	puppeteersCaveInner = 807050001,
	spirunasHouse = 200050001,
	odaHideout = 807050100,
}

-- Map.wz 200050001 portal 2, in00, where the Oda hideout copy sends the user back
hayato.spirunaReturnPortal = 2
hayato.spirunaDoor = "in00"
-- Map.wz 910600100 out00, the hideout's side of scr00
hayato.hideoutEntrance = "out00"

hayato.npc = {
	yukimoriHillside = 9130031,
	yukimoriEntrance = 9130024,
	takedaRoad = 9130055,
	yukimoriOrbis = 9130079,
	yukimura = 9130080,
	francis = 9130067,
	kinoKonoko = 9110002,
	athena = 1012100,
	grendel = 1032001,
	spiruna = 2032001,
	tutorialTakeda = 9131007,
	akechi = 9131000,
	princessNo = 9131005,
}

hayato.medal = {
	bushido = 1142490,
	bladedFalcon = 1142491,
}

hayato.item = {
	simpleIronSword = 1542000,
	musashiHelm = 1003554,
	musashiArmor = 1052463,
	musashiShoes = 1072668,
	musashiGloves = 1082434,
	whiteTigerBlade = 1352800,
	redPotion = 2001500,
	orangePotion = 2001501,
	bluePotion = 2001503,
	whitePotion = 2001502,
	manaElixir = 2001506,
	familiarSealCase = 4033306,
	mysteriousFoxtail = 4033307,
	athenasLetter = 4033308,
}

hayato.mob = {
	odaSoldier = 9421505,
	akechiSoldier = 9421507,
	odaOnmyouji = 9421565,
	blackWingsNinja = 9421566,
}

-- The Kanna events hold no class rule, so Hayato reuses them by name
hayato.event = {
	prologue = "hayato_prologue",
	dojo = "kanna_dojo",
	honnouji = "kanna_story",
	odaTouch = "hayato_oda_touch",
}

function hayato.isHayato(user: User): boolean
	return sengoku.isHayato(user.job)
end

function hayato.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == hayato.kStarted
end

function hayato.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == hayato.kCompleted
end

-- A field script's private copy: moves the user into its own instance first
function hayato.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == hayato.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- The record-only marker 57101 the Npc.wz conditions read, for a Hayato made before creation wrote it
function hayato.ensureMarker(user: User)
	if hayato.isHayato(user) and user:questState(hayato.quest.marker) ~= hayato.kCompleted then
		user:quest(hayato.quest.marker):forceComplete()
	end
end

-- Effect.wz DirectionJP3 kenjiTuto balloons; each placement keeps its own time
hayato.balloonPath = "Effect/DirectionJP3.img/effect/kenjiTuto/balloonMsg/"
-- Map.wz Effect.img JPKenji text0-2: 2000, 3000 and 2000 ms frames
hayato.textMs = 7000
-- The wait before each text, while the field is still dark
hayato.textLeadMs = 1200
-- Effect.wz DirectionJP3 kenjiTuto shingenAttack/0: five 90 ms frames
hayato.shingenAttack = "Effect/DirectionJP3.img/effect/kenjiTuto/shingenAttack/0"
hayato.shingenAttackMs = 450
-- Map.wz Effect.img aran/tutorialGuide2, the attack-key hint the gate fight shows
hayato.attackGuide = "aran/tutorialGuide2"

-- A balloon of the prologue: over the player, or over a field NPC by template id
export type Balloon = {
	index: number,
	ms: number,
	npc: number?,
}

local function me(text: string): direction.Line
	return { text = text, player = true }
end

local function by(speaker: number, text: string): direction.Line
	return { text = text, speaker = speaker }
end

local takeda = hayato.npc.tutorialTakeda
local akechi = hayato.npc.akechi
local princessNo = hayato.npc.princessNo

-- The prologue's lines and balloons by field; no WZ string holds the GMS text, so the order is a server choice
hayato.prologue = {
	easternWall = {
		text = "JPKenji/text0",
		lines = {
			by(takeda, "Finally, the day has come! Today, we will put an end to the so-called Demon King. Today we wipe Oda Nobunaga from history!"),
			me("My hands shake with anticipation. The disgrace of the Matsuyama clan will haunt me no more."),
			by(takeda, "Clear your head, falcon. You get all emotional on me, and I'll shave your head bald."),
			me("The Mist Cutter yearns for vengeance. That is the only emotion I feel."),
			by(takeda, "Hahahaha! You're just as serious as I'd heard you were. I like that. How about you start the attack on Honnou-ji?"),
			me("The Eastern Door?"),
			by(takeda, "Get over the wall and open up the eastern gate. My cavalry will be waiting for you on the other side, ready to trample the enemy into submission."),
			me("All right, but I hope your horsemen will forgive me when there are no enemies left to be trampled."),
			by(takeda, "Haha. I wish I could adopt you! Good luck out there, soldier. Try not to beat them all!"),
		},
		message = "Climb the Honnou-ji wall and open the Eastern Door.",
	},
	easternWallClimb = {
		text = "JPKenji/text1",
	},
	easternGrounds = {
		balloons = {
			{ index = 0, ms = 2000 },
			{ index = 1, ms = 2300 },
			{ index = 2, ms = 2300 },
		} :: { Balloon },
		lines = { me("Take down all the enemies and open the east gate!") },
	},
	gate = {
		blocked = "The Eastern Door will not budge while Oda's men stand guard.",
	},
	easternGroundsGate = {
		lines = {
			by(takeda, "You did all right, samurai. I'll let you join my side for now."),
			me("The battle goes well. I fear the Uesugi troops barged in too early. They may require assistance."),
			by(takeda, "Wouldn't surprise me. Kenshin couldn't keep her men under control if she had a stack of gold for each of them. It's not like her to be early though..."),
			by(takeda, "It's not important. We're doing well so far and I hate to break good momentum. Men, prepare for the final charge! TO THE TEMPLE!"),
			me("We shall meet again, Tiger of Kai!"),
		},
		elsewhere = "Get over the Honnou-ji wall and open the Eastern Door.",
	},
	courtyard = {
		text = "JPKenji/text2",
		meeting = {
			by(akechi, "A little deer comes to meet the tiger? You cannot possibly belong to the Oda clan. You are far too unkempt. What brings you to Honnou-ji?"),
			me("#b(This woman appears delicate, but her voice is deep and rough with callous intent. Could she be one of Oda's?)#k"),
			me("My name is Anegasaki Kenji, eldest son of Anegasaki Tomonobu, retainer to the Matsuyama clan. I have come to avenge my family and rescue the princess. Who are you, fair maiden?"),
			by(akechi, "Hehe, am I truly so fair that you would mistake me for a maiden? I vaguely recall an unimportant family from the southwest named Matsuyama, though I thought I had put it from my memory long ago."),
			me("Only Nobunaga's followers would be so sharp of tongue and empty of mind. I do not relish harming one so beautiful, but my katana is less discerning."),
			me("I will give you one last chance to tell me your name. Bear in mind, it will be the last thing you say on this plane of existence."),
			by(takeda, "No need to get caught up dealing with this louse, Hayato."),
		},
		takedaArrives = {
			me("Master Shingen!"),
			by(takeda, "Honnou-ji has fallen on worse times than I'd hoped. Though I can't say I'm surprised, now that I see one of Oda's Four Heavenly Kings standing before me. Wouldn't you agree, Akechi Mitsuhide?!"),
		},
		firstBalloons = {
			{ index = 0, ms = 2000 },
			{ index = 3, ms = 2300 },
			{ index = 4, ms = 2000 },
		} :: { Balloon },
		standoff = {
			by(akechi, "You are slightly less idiotic than your portrait made you out to be, Takeda Shingen. Yet you figured out what is going on here, and you figured out that I was the one who started this rebellion. Bravo, you goonish oaf. Bravo!"),
			by(takeda, "I've been told you're the kind of guy that'd stab his mother in the back for the right price. How about you and I team up, turn the tables on the Demon King?"),
			me("You would count yourself in league with this trickster?! This scoundrel who destroyed my family?! I will not let that happen! Prepare yourself, Akechi Mitsuhide!"),
		},
		clash = {
			{ index = 5, ms = 2000 },
			{ index = 6, ms = 2300, npc = takeda },
			{ index = 7, ms = 2000, npc = takeda },
			{ index = 8, ms = 2000 },
			{ index = 9, ms = 2300, npc = takeda },
			{ index = 10, ms = 2000 },
		} :: { Balloon },
		parting = {
			{ index = 11, ms = 2000, npc = akechi },
			{ index = 12, ms = 2000, npc = akechi },
			{ index = 13, ms = 2000, npc = takeda },
		} :: { Balloon },
		-- Map.wz 807100003 puts Akechi at x -105; Takeda steps in beside the player
		takedaX = 92,
		takedaY = 32,
	},
	templePlaza = {
		lines = {
			me("Please step aside, madam, I have no quarrel with you."),
			by(princessNo, "How dare you speak to me in such a familiar tongue. I am Kichou, daughter of Saitou Dousan, lawful wife of the Demon King!"),
			me("The tales of your beauty are not exaggerations, Lady No, but you must stand aside. Your husband is my sworn enemy."),
			by(princessNo, "Cocky little brat! You will beg me for death before I am done!"),
		},
		balloons = {
			{ index = 14, ms = 2000, npc = princessNo },
			{ index = 15, ms = 2000, npc = princessNo },
			{ index = 16, ms = 2000, npc = princessNo },
			{ index = 17, ms = 2000 },
		} :: { Balloon },
	},
}

-- 807100001's floor at y 32: one Oda Soldier and one Akechi Soldier at each x
hayato.gateSoldierXs = { 107, 210, 495, 543 }
hayato.gateSoldierY = 32

-- The prologue instance's fields, the entry first
hayato.prologueFields = {
	hayato.field.easternWall,
	hayato.field.easternWallClimb,
	hayato.field.easternGrounds,
	hayato.field.easternGroundsGate,
	hayato.field.courtyard,
	hayato.field.templePlaza,
}

return hayato
