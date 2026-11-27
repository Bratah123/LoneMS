--!strict
-- Shared ids and flows of the Cygnus Knights advancement, the class pick to 4th job
local cygnus = {}

cygnus.kNotStarted = 0
cygnus.kStarted = 1
cygnus.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
cygnus.kSharedInstance = 0

-- Noblesse, the job of every Cygnus Knight before the class pick
cygnus.noblesse = 1000

-- The job branch (job / 100) of each class
cygnus.branch = {
	dawnWarrior = 11,
	blazeWizard = 12,
	windArcher = 13,
	nightWalker = 14,
	thunderBreaker = 15,
}

cygnus.npc = {
	empress = 1101000,
	neinheart = 1101002,
	wiz = 2040052,
	oldBook = 1104302,
	bookChiefKnight = 1104303,
	wightmare = 1104300,
	wreckHawkeye = 1102112,
}

cygnus.quest = {
	fivePaths = 20860,
	endOfTraining = 20870,
	secretMission = 20880,
	bookOfAncient = 20881,
	closeCall = 20882,
	knightsValor = 20883,
	darkSea = 20890,
	darkPlace = 20891,
	returnToEreve = 20892,
	nightmare = 20893,
	empressChiefKnight = 20894,
}

cygnus.field = {
	ereve = 130000000,
	drillHallEntrance = 130020000,
	secondDrillHall = 913001000,
	jobDemo = 913040100,
	heliosLibrary = 222020000,
	heliosSecondFloor = 222020100,
	secretLibrary = 922030400,
	darkPlace = 913031000,
	nightmare = 913031001,
	nightmareFight = 913031002,
	wreckedShip = 913031003,
}

cygnus.portal = {
	secondDrillHall = "in01",
	secretLibraryDoor = "in00",
	heliosLibraryStairs = "in01",
	wreckedShipHawkeye = "st00",
}

cygnus.mob = {
	examTiguru = 9001011,
	henchman = 9300470,
	dreamCygnus = 9300742,
}

cygnus.event = {
	secondDrillHall = "cygnus_second_dh",
	secretLibrary = "cygnus_secret_library",
	nightmare = "cygnus_nightmare",
}

-- The Quest.wz lvmin of 20860, 20870, 20880 and 20890
cygnus.firstJobLevel = 10
cygnus.secondJobLevel = 30
cygnus.thirdJobLevel = 60
cygnus.fourthJobLevel = 100

-- The 20871-20875 end demand
cygnus.examKills = 30

-- The QR 20891 value the 20891 end demand reads, Quest.wz infoex
cygnus.darkPlaceRecord = "dream"

-- The last Scene of Effect.wz Direction.img/cygnusJobTutorial, played in 913040106
cygnus.jobDemoLastScene = 6

-- 922030400 summon_q20882 spots: the floor at y -29, from x -400 to 400
cygnus.henchmanCount = 15
cygnus.henchmanFirstX = -280
cygnus.henchmanSpacing = 40
cygnus.libraryFloorY = -29
cygnus.bookChiefKnightX = 100

-- 913031002 cygnus_nightmare2: where the dream's Cygnus appears
cygnus.dreamCygnusX = 238
cygnus.dreamCygnusY = 109

export type KnightClass = {
	name: string,
	knight: number,
	firstJobQuest: number,
	firstJob: number,
	stat: string,
	gifts: { [number]: number },
	room: string,
	-- The quest's Say.img start pages, the last one the question
	offer: { string },
	accepted: string,
	farewell: { string },
	-- Npc.wz d0 / d1 of the Chief Knight
	lines: { string },
	-- The 2nd job exam, nil while its end script is not written
	exam: number?,
	secondJob: number?,
	examFarewell: string?,
	-- The class's own 1st job lesson at its Chief Knight and the skill its end asks for
	maintenanceQuest: number?,
	maintenanceSkill: number?,
	-- A talk quest the client starts by itself and the Chief Knight ends
	comboQuest: number?,
}

-- The Quest.wz Say yes line of Learn to Combo (20852), said as Hawkeye ends it
cygnus.comboFarewell = "Sharp one, aren't ye? Thanks for listenin' to me ramble on. I wish ye the best in yer adventures. I'll be watchin' from afar."

-- Each Cygnus class by job branch (job / 100)
cygnus.classes = {
	[cygnus.branch.dawnWarrior] = {
		name = "Dawn Warrior",
		knight = 1101003,
		firstJobQuest = 20861,
		firstJob = 1100,
		stat = "str",
		gifts = { [1402001] = 1 },
		room = "Equip inventory",
		offer = {
			"I am #p1101003#, #bChief Knight of the Light#k, leader of the #bDawn Warriors#k. If you pursue the path of the Dawn Warrior, you will be under my command. ",
			"A Dawn Warrior is more than a Warrior. We are swordsmen and swordswomen of light! We deal with enemies head on, relying on our strength and stamina to win the day! #bWe have high STR and balanced DEX#k.",
			"We are blessed by #bSoul, the spirit of light#k. If you join us, Soul will become your combat partner and guardian, always by your side in battle.",
			"Only those who possess a burning heart, sharp eyes, an even sharper blade, and undying loyalty to the empress are suited to be Dawn Warriors. Let me know if you wish to pursue this glorious path!",
		},
		accepted = "Make a decision that you will not regret.",
		farewell = {
			"From this day on, you are a #bDawn Warrior#k, a knight of light under my command. Take this #b#t1402001##k. A Dawn Warrior fights with a two-handed sword.",
			"I have put your AP into #bSTR#k. Keep a share of DEX as you grow, and let Soul guide your blade. Return to Ereve at level 30, and #p1101002# will call you to the Knighthood Exam.",
		},
		lines = {
			"Are you interested in becoming a Dawn Warrior, a Knight of Light?",
			"My loyalty to the Empress will never waver.",
		},
		exam = 20871,
		secondJob = 1110,
		examFarewell = "You are a #bDawn Warrior#k of the Cygnus Knights now, an official knight of light. The honor of the knights rests on your shoulders.",
	},
	[cygnus.branch.blazeWizard] = {
		name = "Blaze Wizard",
		knight = 1101004,
		firstJobQuest = 20862,
		firstJob = 1200,
		exam = 20872,
		secondJob = 1210,
		stat = "int",
		gifts = { [1382000] = 1 },
		room = "Equip inventory",
		offer = {
			"Oooh! A new knight! Nice to meet ya! I'm #p1101004#, #bChief Knight of Fire#k and #bleader of the Blaze Wizards#k.",
			"Sooooo, Blaze Wizards are like Magicians in that we have #bhigh INT and Magic ATT#k and loathe melee combat, but we're also so much more!",
			"We've bonded with #bIgnis, the spirit of fire#k! You can summon him to fight with you in battles, which makes you super duper extra powerful! That's something regular old Magicians can only dream of. ",
			"We're looking for people who have a passion to succeed... people who never ever give up, no matter how scary their enemies are. If you think you have the spark and sizzle to be a #bBlaze Wizard#k, let me know!",
		},
		accepted = "Pursue that path that fits YOU!",
		farewell = {
			"Yay! You're a #bBlaze Wizard#k now! Here's a #b#t1382000##k to get you started. Ignis is gonna love you!",
			"I put your AP into #bINT#k, so your fire burns extra hot. Come back to Ereve at level 30, and #p1101002# will call you to the Knighthood Exam.",
		},
		lines = {
			"Are you interested in becoming a Blaze Wizard, a Knight of Fire?",
			"I would like nothing more than to protect this peaceful land under the guidance of the Empress.",
		},
	},
	[cygnus.branch.windArcher] = {
		name = "Wind Archer",
		knight = 1101005,
		firstJobQuest = 20863,
		firstJob = 1300,
		exam = 20873,
		secondJob = 1310,
		stat = "dex",
		gifts = { [1452051] = 1, [2060000] = 500 },
		room = "Equip and Use inventories",
		offer = {
			"Nine hundred ninety-nine... And one thousand. Pardon me, I was just finishing my daily push-ups. So, you wish to be a knight? I am #p1101005#, #bChief Knight of Wind#k and #bleader of the Wind Archers#k.",
			"Wind Archers are like Bowmen. We shoot arrows at enemies from a distance and #bpossess high DEX to ensure accuracy in our attacks.#k You don't mind if I do crunches while we talk, do you? ",
			"Where was I? Oh yes. Unlike Bowmen, we are aided by #bVentus, the spirit of wind#k, who protects us and enhances our arrows.",
			"Wind is the symbol of freedom, but freedom without discipline is just self-indulgence, which I don't tolerate. If you think you can balance freedom with restraint, the path of the #bWind Archer#k may be for you. Let me know if it is. In the meantime, I have to get started on my squats.",
		},
		accepted = "I await your decision...",
		farewell = {
			"You are a #bWind Archer#k now. Take this #b#t1452051##k and a quiver of #b#t2060000##k. Ventus will carry your arrows true.",
			"I have put your AP into #bDEX#k. Discipline, every day. Return to Ereve at level 30, and #p1101002# will call you to the Knighthood Exam.",
		},
		lines = {
			"Are you interested in becoming a Wind Archer, a Knight of Wind?",
			"I feel an auspicious breeze emanating from you.",
		},
	},
	[cygnus.branch.nightWalker] = {
		name = "Night Walker",
		knight = 1101006,
		firstJobQuest = 20864,
		firstJob = 1400,
		exam = 20874,
		secondJob = 1410,
		stat = "luk",
		gifts = { [1472000] = 1, [2070015] = 3000 },
		room = "Equip and Use inventories",
		offer = {
			"So you've willingly chosen to become a knight. How... curious. My name is #p1101006#, #bChief Knight of Darkness#k and #bleader of the Night Walkers#k. I suppose I'll have to keep you around if you choose this path.",
			"Night Walkers are essentially Thieves. We attack from afar and #brely on luck and cunning to get past obstacles#k. I wonder if you have the cunning it takes to be one of us...",
			"We are protected by #bUmbra, the spirit of darkness#k, who aids us in our fights. We dabble in poisons and let no one but ourselves direct our paths.",
			"We operate in shadow, doing things to carry out justice other knights would never dirty their hands with. And that is all I am willing to share. If you wish to become a #bNight Walker#k, I will not stop you.",
		},
		accepted = "Pursue a path that will leave you with no regrets. ",
		farewell = {
			"You walk in the shadows now, #bNight Walker#k. Take this #b#t1472000##k and these #b#t2070015##k. Umbra will do the rest.",
			"Your AP is in #bLUK#k. Return to Ereve at level 30, and #p1101002# will call you to the Knighthood Exam. Try not to get yourself killed before then.",
		},
		lines = {
			"Are you interested in becoming a Night Walker, a Knight of Darkness?",
			"*Sigh.* The Black Mage...",
		},
	},
	[cygnus.branch.thunderBreaker] = {
		name = "Thunder Breaker",
		knight = 1101007,
		firstJobQuest = 20865,
		firstJob = 1500,
		exam = 20875,
		secondJob = 1510,
		maintenanceQuest = 20844,
		maintenanceSkill = 15001020,
		comboQuest = 20852,
		stat = "str",
		gifts = { [1482000] = 1 },
		room = "Equip inventory",
		offer = {
			"So ye've past the test and are ready to choose yer path, eh? Well, if ye choose to be a Thunder Breaker, I'd be delighted to welcome ye to me metaphorical crew.",
			"A Thunder Breaker is like a Brawler. #bWe use STR to pound our enemies with naught but our knuckles!#k",
			"We've made a pact with #bFulgar, the spirit of lightning#k, who'll fight with us, guard us, and even jump into our knuckles now and then for a little extra oomph.",
			"Even though we fight with our fists, we're not barbarians! I expect me crew to treat others with kindness and be real refined-like, savvy? If yer on board with that philosophy, I'd love for ye to join the path of #bThunder Breaker#k.",
		},
		accepted = "I'll wait for ye to decide what ye want to do.",
		farewell = {
			"Welcome aboard, #bThunder Breaker#k! Here be a #b#t1482000##k for them fists o' yers. Fulgar's itchin' for a fight!",
			"I put yer AP into #bSTR#k. Come back to Ereve at level 30, and #p1101002# will call ye to the Knighthood Exam.",
		},
		lines = {
			"Are you interested in becoming a Thunder Breaker, a Knight of Lightning?",
			"Ahhh... I can't wait to face the Black Mage and emerge victorious!",
		},
	},
} :: { [number]: KnightClass }

-- The 2nd job exams 20871-20875, the ones the Second Drill Hall admits
cygnus.exams = { 20871, 20872, 20873, 20874, 20875 }

-- The job each step's end script grants: q20883e from a 2nd job, q20894s from a 3rd job
cygnus.nextJob = {
	third = { [1110] = 1111, [1210] = 1211, [1310] = 1311, [1410] = 1411, [1510] = 1511 },
	fourth = { [1111] = 1112, [1211] = 1212, [1311] = 1312, [1411] = 1412, [1511] = 1512 },
}

export type Title = {
	quest: number,
	medal: number,
}

-- The title quests (QuestInfo viewMedalItem), lowest first
cygnus.titles = {
	{ quest = 29906, medal = 1142066 },
	{ quest = 29907, medal = 1142067 },
	{ quest = 20767, medal = 1142068 },
	{ quest = 20768, medal = 1142069 },
} :: { Title }

-- The fields of the binding's DialogOptions
type Dialog = { noEsc: boolean?, playerSpeaks: boolean?, flip: boolean?, boxChat: boolean?, color: number? }

local player: Dialog = { playerSpeaks = true }

local function isStarted(user: User, questId: number): boolean
	return user:questState(questId) == cygnus.kStarted
end

local function isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == cygnus.kCompleted
end

local function sayPages(npc: Npc, pages: { string }, last: boolean)
	for index, page in pages do
		if index == #pages and last then
			npc:sayOk(page)
		elseif index == 1 then
			npc:sayNext(page)
		else
			npc:sayNextPrev(page)
		end
	end
end

-- Every job from Noblesse 1000 to the 4th jobs 1512
function cygnus.isKnight(user: User): boolean
	local branch = math.floor(user.job / 100)
	return branch >= 10 and branch <= 15
end

function cygnus.classOf(user: User): KnightClass?
	return cygnus.classes[math.floor(user.job / 100)]
end

function cygnus.startedExam(user: User): number?
	for _, id in cygnus.exams do
		if isStarted(user, id) then
			return id
		end
	end
	return nil
end

local function startedClassQuest(user: User): KnightClass?
	for _, class in cygnus.classes do
		if isStarted(user, class.firstJobQuest) then
			return class
		end
	end
	return nil
end

-- The end script of 20861-20865, also run by the Chief Knight once the offer is accepted
function cygnus.finishFirstJob(npc: Npc, user: User, quest: Quest, class: KnightClass, confirm: boolean)
	if user.job ~= cygnus.noblesse then
		npc:sayOk("You have already chosen your path.")
		return
	end
	if user.level < cygnus.firstJobLevel then
		npc:sayOk(`Come back when you reach level #b{cygnus.firstJobLevel}#k.`)
		return
	end
	if confirm and not npc:askYesNo(`So you wish to become a #b{class.name}#k? Once you choose, there is no turning back.`) then
		npc:sayOk("Take your time. Come back when you have made up your mind.")
		return
	end
	if not user:canExchange(class.gifts) then
		npc:sayOk(`Make room in your {class.room} first. I have something for you.`)
		return
	end
	if quest.state == cygnus.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("You cannot begin this path right now.")
		return
	end
	if quest.state == cygnus.kStarted and not quest:complete(npc.id) then
		npc:sayOk("You cannot begin this path right now.")
		return
	end
	user:setJob(class.firstJob)
	user:resetAp(class.stat)
	user:exchange(class.gifts)
	sayPages(npc, class.farewell, true)
end

local function offerFirstJob(npc: Npc, user: User, quest: Quest, class: KnightClass)
	local pages = class.offer
	for index = 1, #pages - 1 do
		if index == 1 then
			npc:sayNext(pages[index])
		else
			npc:sayNextPrev(pages[index])
		end
	end
	if not npc:askAccept(pages[#pages]) then
		npc:sayOk(class.accepted)
		return
	end
	cygnus.finishFirstJob(npc, user, quest, class, false)
end

-- The end script of 20871-20875: the exam's 30 kills buy the 2nd job
function cygnus.finishExam(npc: Npc, user: User, quest: Quest, class: KnightClass)
	local secondJob = class.secondJob
	if secondJob == nil or user.job ~= class.firstJob then
		npc:sayOk("You have already passed your Knighthood Exam.")
		return
	end
	if quest.state == cygnus.kNotStarted or (quest.state == cygnus.kStarted and not quest:canComplete(npc.id)) then
		npc:sayOk(`You have not completed your task. Defeat {cygnus.examKills} Tiguru of Exam monsters at the #bSecond Drill Hall#k.`)
		return
	end
	npc:sayNext("You have completed the Knighthood Exam. You are no longer a Knight-in-Training, but a full-fledged official knight.")
	if not npc:askYesNo("Are you ready to take your oath as an official knight of the Empress?") then
		npc:sayOk("Come back when you are ready to take your oath.")
		return
	end
	if quest.state == cygnus.kStarted and not quest:complete(npc.id) then
		npc:sayOk(`You have not completed your task. Defeat {cygnus.examKills} Tiguru of Exam monsters at the #bSecond Drill Hall#k.`)
		return
	end
	user:setJob(secondJob)
	npc:sayOk(class.examFarewell or "The honor of the Cygnus Knights rests on your shoulders.")
end

local function sendToDrillHall(npc: Npc, user: User, refusal: string)
	if npc:askYesNo(`Shall I send you to the #b#m{cygnus.field.drillHallEntrance}##k? The #bSecond Drill Hall#k is behind its second door.`) then
		user:warp(cygnus.field.drillHallEntrance, cygnus.portal.secondDrillHall)
	end
	npc:sayOk(refusal)
end

local function offerExam(npc: Npc, user: User, quest: Quest)
	if not npc:askAccept("Are you ready for your Knighthood Exam? Pass it, and you'll be one step further on the glorious path to ultimate knighthood! Are you ready to begin right now?") then
		npc:sayOk("Talk to me when you're ready to start the exam.")
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("You cannot take the exam right now.")
		return
	end
	npc:sayNext(`The exam is simple. Head to the #bSecond Drill Hall#k at the end of the Training Forest and defeat {cygnus.examKills} Tiguru of Exam monsters.`)
	sendToDrillHall(npc, user, "I will bestow knighthood upon you when your task is complete.")
end

-- The start and end script of a class's Knight Maintenance (20844), also run by its Chief Knight
function cygnus.knightMaintenance(npc: Npc, user: User, quest: Quest, class: KnightClass)
	local skill = class.maintenanceSkill
	if skill == nil then
		npc:sayOk(class.lines[2])
		return
	end
	if quest.state == cygnus.kCompleted then
		npc:sayOk(`You should be ready for a good hunt now. #p{cygnus.npc.neinheart}# has some new mission for you. Go talk to him.`)
		return
	end
	if quest.state == cygnus.kNotStarted then
		if user.job ~= class.firstJob then
			npc:sayOk(class.lines[2])
			return
		end
		npc:sayNext("You get AP and SP if you train hard and level up. You can use these to enhance your abilities.")
		npc:sayNextPrev("Open the stats window with the #bS#k key and assign your AP to the stats your class needs. The #bAuto-Assign#k button raises whatever is most useful for you.")
		npc:sayNextPrev(`Open the skill window with the #bK#k key and use your SP to raise #b#q{skill}##k, your first attack skill.`)
		if not quest:start(npc.id) then
			npc:sayOk("You cannot begin this lesson right now.")
			return
		end
		npc:sayOk("Use the AP and SP you received when you became a Knight-in-Training, then come and see me again.")
		return
	end
	npc:sayNext("Well? Did you try hunting after you used your new SP? Am I getting ahead of myself here?")
	if user:skillLevel(skill) < 1 then
		npc:sayOk(`Hit the K key to open your skill window, and put a point into #q{skill}#.`)
		return
	end
	if not quest:complete(npc.id) then
		npc:sayOk("Come back to me once you have used your new SP.")
		return
	end
	npc:sayOk(`You should be ready for a good hunt now. #p{cygnus.npc.neinheart}# has some new mission for you. Go talk to him.`)
end

-- The exam has come due: its call is done or the exam itself is under way
local function examDue(user: User, class: KnightClass): boolean
	local exam = class.exam
	if exam == nil then
		return false
	end
	return user:questState(exam) ~= cygnus.kNotStarted or isCompleted(user, cygnus.quest.endOfTraining)
end

-- The class's own 1st job steps at its Chief Knight. True when one of them took the click
local function classLessons(npc: Npc, user: User, class: KnightClass): boolean
	local combo = class.comboQuest
	if combo ~= nil and isStarted(user, combo) then
		if user:quest(combo):forceComplete(npc.id) then
			npc:sayOk(cygnus.comboFarewell)
			return true
		end
	end
	local maintenance = class.maintenanceQuest
	local skill = class.maintenanceSkill
	if maintenance == nil or skill == nil then
		return false
	end
	local quest = user:quest(maintenance)
	if quest.state == cygnus.kCompleted then
		return false
	end
	local novice = user.job == class.firstJob and not examDue(user, class)
	local endable = quest.state ~= cygnus.kNotStarted and user:skillLevel(skill) >= 1
	if not novice and not endable then
		return false
	end
	cygnus.knightMaintenance(npc, user, quest, class)
	return true
end

-- A Chief Knight in Ereve: the class's 1st job without the bulb, its lessons, then its exam
function cygnus.chiefKnight(npc: Npc, user: User, branch: number)
	local class = cygnus.classes[branch]
	if cygnus.classOf(user) == class and classLessons(npc, user, class) then
		return
	end
	if user.job == cygnus.noblesse then
		local quest = user:quest(class.firstJobQuest)
		if quest.state ~= cygnus.kNotStarted then
			cygnus.finishFirstJob(npc, user, quest, class, true)
			return
		end
		if quest:canStart(npc.id) then
			offerFirstJob(npc, user, quest, class)
			return
		end
		if not isCompleted(user, cygnus.quest.fivePaths) then
			npc:sayOk(`{class.lines[1]} Speak to #b#p{cygnus.npc.neinheart}##k first. He decides who may become a Knight-in-Training.`)
			return
		end
		local chosen = startedClassQuest(user)
		if chosen ~= nil then
			npc:sayOk(`You have already chosen the path of the #b{chosen.name}#k. Speak to #b#p{chosen.knight}##k.`)
			return
		end
		npc:sayOk(class.lines[1])
		return
	end
	local exam = class.exam
	if user.job ~= class.firstJob or exam == nil then
		npc:sayOk(class.lines[2])
		return
	end
	local quest = user:quest(exam)
	if quest.state == cygnus.kStarted then
		if quest:canComplete(npc.id) then
			cygnus.finishExam(npc, user, quest, class)
			return
		end
		npc:sayNext(`You have not completed your task. Defeat {cygnus.examKills} Tiguru of Exam monsters at the #bSecond Drill Hall#k.`)
		sendToDrillHall(npc, user, "Come back when you have defeated them.")
		return
	end
	if quest.state == cygnus.kCompleted then
		cygnus.finishExam(npc, user, quest, class)
		return
	end
	if user.level < cygnus.secondJobLevel then
		npc:sayOk(`Train hard. Return to me at level #b{cygnus.secondJobLevel}#k for your Knighthood Exam.`)
		return
	end
	if not isCompleted(user, cygnus.quest.endOfTraining) then
		npc:sayOk(`#b#p{cygnus.npc.neinheart}##k wishes to see you before your Knighthood Exam.`)
		return
	end
	if quest.state == cygnus.kNotStarted and quest:canStart(npc.id) then
		offerExam(npc, user, quest)
		return
	end
	npc:sayOk(class.lines[2])
end

-- The start script of 20870, also Neinheart's: the call to the Knighthood Exam
function cygnus.endOfTraining(npc: Npc, user: User, quest: Quest)
	local class = cygnus.classOf(user)
	if class == nil or user.job ~= class.firstJob then
		npc:sayOk("You are not a Knight-in-Training.")
		return
	end
	if quest.state == cygnus.kCompleted then
		npc:sayOk(`Your Chief Knight, #b#p{class.knight}##k, holds your Knighthood Exam.`)
		return
	end
	local inEreve = user.fieldId == cygnus.field.ereve
	npc:sayNext("#h0#, you have done surprisingly well. With your level of experience, you are ready to become an official knight.")
	local question = `Take the #bKnighthood Exam#k from #b#p{class.knight}##k. Pass it, and you will be a full-fledged knight.`
	if not inEreve then
		question ..= "\r\n\r\n#e(You will be moved to Ereve after you accept.)#n"
	end
	if not npc:askAccept(question) then
		npc:sayOk("Tsk, and you say you want to become a knight.")
		return
	end
	if quest.state == cygnus.kNotStarted and not quest:start(cygnus.npc.neinheart) then
		npc:sayOk("You are not ready for the exam yet.")
		return
	end
	if quest.state == cygnus.kStarted and not quest:complete(cygnus.npc.neinheart) then
		npc:sayOk("You are not ready for the exam yet.")
		return
	end
	if not inEreve then
		user:warp(cygnus.field.ereve)
	end
	npc:sayOk(`Go to #b#p{class.knight}##k. Do not keep a Chief Knight waiting.`)
end

local function offerSecretMission(npc: Npc, user: User, quest: Quest)
	npc:sayNext("I have a job for you. I expect you to handle it quickly and discreetly.")
	if not npc:askAccept(`Retrieve a book from Wiz the Librarian at the #b#m{cygnus.field.heliosLibrary}##k. Don't ask questions. Just be quick about it.\r\nI'll send you to the library entrance right away.`) then
		npc:sayOk("Tsk, and you say you want to become a knight.")
		return
	end
	if quest.state == cygnus.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("You are not ready for this mission yet.")
		return
	end
	user:warp(cygnus.field.heliosSecondFloor, cygnus.portal.heliosLibraryStairs)
end

local function offerDarkSea(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Oh. You. I almost forgot about you. But since you're here... I have a task.")
	npc:sayNextPrev("I've received word that members of the #rBlack Wings#k have been spotted around #b#m230040400##k, in the Aqua Road Deep Sea region. ")
	if not npc:askAccept("They must be there for a reason. Find out what it is.\r\n(You will be moved to The Grave of a Wrecked Ship after you accept.)") then
		npc:sayOk("Please do not waste my time. I have precious little of it as it is.")
		return
	end
	if quest.state == cygnus.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("You are not ready for this mission yet.")
		return
	end
	user:warp(cygnus.field.wreckedShip)
end

local function offerReport(npc: Npc, quest: Quest)
	npc:sayNext("I trust you can give me a full report on what the Black Wings are up to?")
	npc:sayNextPrev("I see. Whisked away the moment you touched one of them... Interesting. I believe you, of course. One hundred percent.")
	if not npc:askAccept("If Hawkeye is investigating the area, I trust he'll do a thorough job. In the meantime, deliver my report to the Empress.") then
		npc:sayOk("Oh? Did you have something more important to do? More important than saving the entire world from the clutches of the Black Mage?")
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("You are not ready for this mission yet.")
		return
	end
	npc:sayOk("Here is the report. Try not to spill coffee on it.")
end

-- The end script of 20883: the 3rd job by the next-job table
function cygnus.finishKnightsValor(npc: Npc, user: User, quest: Quest)
	local nextJob = cygnus.nextJob.third[user.job]
	if nextJob == nil or quest.state == cygnus.kNotStarted then
		npc:sayOk("You have nothing to report to me.")
		return
	end
	npc:sayNext("#h0#, it is fortunate that you protected the book from the Black Wings. It holds tremendous value. I must admit your bravery.")
	if not npc:askYesNo("The Empress has recognized your courage and raises your rank among the knights. Do you accept?") then
		npc:sayOk("Let me know when you wish to accept it.")
		return
	end
	if quest.state == cygnus.kStarted and not quest:complete(npc.id) then
		npc:sayOk("You have nothing to report to me.")
		return
	end
	user:setJob(nextJob)
	npc:sayOk("From now on, you are an elite member of the knights. You will be given harder missions, but I expect you will manage.")
end

local function neinheartFirstJob(npc: Npc, user: User, class: KnightClass)
	local training = user:quest(cygnus.quest.endOfTraining)
	if training.state ~= cygnus.kCompleted and user.level >= cygnus.secondJobLevel then
		cygnus.endOfTraining(npc, user, training)
		return
	end
	if training.state == cygnus.kCompleted then
		npc:sayOk(`Your Chief Knight, #b#p{class.knight}##k, holds your Knighthood Exam.`)
		return
	end
	npc:sayOk(`If you are a Cygnus Knight, then you have duties you must perform. Come back at level #b{cygnus.secondJobLevel}#k.`)
end

local function neinheartSecondJob(npc: Npc, user: User)
	local valor = user:quest(cygnus.quest.knightsValor)
	if valor.state ~= cygnus.kNotStarted then
		cygnus.finishKnightsValor(npc, user, valor)
		return
	end
	if user.level < cygnus.thirdJobLevel then
		npc:sayOk(`Can you do what's required for the sake of the Empress? Come back at level #b{cygnus.thirdJobLevel}#k.`)
		return
	end
	local mission = user:quest(cygnus.quest.secretMission)
	if mission.state ~= cygnus.kCompleted then
		offerSecretMission(npc, user, mission)
		return
	end
	if isStarted(user, cygnus.quest.bookOfAncient) or isStarted(user, cygnus.quest.closeCall) then
		if npc:askYesNo(`The book is still at the #b#m{cygnus.field.heliosLibrary}##k. Shall I send you back there?`) then
			user:warp(cygnus.field.heliosSecondFloor, cygnus.portal.heliosLibraryStairs)
		end
		npc:sayOk("Be quick about it.")
		return
	end
	npc:sayOk(`#b#p{cygnus.npc.wiz}##k at the #b#m{cygnus.field.heliosLibrary}##k is waiting for you.`)
end

local function neinheartThirdJob(npc: Npc, user: User)
	if user.level < cygnus.fourthJobLevel then
		npc:sayOk(`If you are a Cygnus Knight, then you have duties you must perform. Come back at level #b{cygnus.fourthJobLevel}#k.`)
		return
	end
	local darkSea = user:quest(cygnus.quest.darkSea)
	if darkSea.state == cygnus.kNotStarted then
		offerDarkSea(npc, user, darkSea)
		return
	end
	if darkSea.state == cygnus.kStarted or isStarted(user, cygnus.quest.darkPlace) then
		if npc:askYesNo(`Your mission at #b#m{cygnus.field.wreckedShip}##k is not done. Shall I send you back there?`) then
			user:warp(cygnus.field.wreckedShip)
		end
		npc:sayOk("Thoroughly investigate it. Report to me any abnormalities.")
		return
	end
	local report = user:quest(cygnus.quest.returnToEreve)
	if report.state == cygnus.kNotStarted and report:canStart(npc.id) then
		offerReport(npc, report)
		return
	end
	if report.state == cygnus.kStarted then
		npc:sayOk(`What is it about this simple task that you do not understand? Take this report to #b#p{cygnus.npc.empress}##k.`)
		return
	end
	npc:sayOk(`#b#p{cygnus.npc.empress}##k wishes to see you.`)
end

local function classPick(npc: Npc, user: User)
	local five = user:quest(cygnus.quest.fivePaths)
	if five.state == cygnus.kCompleted then
		local chosen = startedClassQuest(user)
		if chosen ~= nil then
			npc:sayOk(`You have chosen the path of the #b{chosen.name}#k. Speak to #b#p{chosen.knight}##k.`)
			return
		end
		npc:sayOk("My chief knights are over to the left. Speak to them to learn more about each path.")
		return
	end
	if user.level < cygnus.firstJobLevel then
		npc:sayOk(`Can you do what's required for the sake of the Empress? Come back when you reach level #b{cygnus.firstJobLevel}#k.`)
		return
	end
	if five.state == cygnus.kStarted then
		if five:complete(npc.id) then
			npc:sayOk("My chief knights are over to the left. Speak to them to learn more about each path.")
			return
		end
		npc:sayOk("Return to me when you've made up your mind.")
		return
	end
	local choice = npc:askMenuText("I'm shocked. You actually possessed the perseverance to make it to level 10. As a matter of course, I'm promoting you to Knight-in-Training, but first tell me, which knight's path do you intend to take?\r\n#L0##bI am ready to choose my path.#l\r\n#L1##bShow me the five paths first.#l")
	if choice == 1 then
		user:warp(cygnus.field.jobDemo)
	end
	npc:sayNext("There are 5 different paths. I don't believe in second chances, so once you pick, I won't allow you to change your mind.")
	if not npc:askAccept("This is a significant decision. Take time to think it over.") then
		npc:sayOk("They are all good paths. Return to me when you've made up your mind.")
		return
	end
	if not five:start(npc.id) or not five:complete(npc.id) then
		npc:sayOk("Return to me when you've made up your mind.")
		return
	end
	npc:sayOk("My chief knights are over to the left. Speak to them to learn more about each path.")
end

-- Neinheart (1101002) in Ereve: the class pick and every bulb of the line
function cygnus.neinheart(npc: Npc, user: User): boolean
	if npc.id ~= cygnus.npc.neinheart or not cygnus.isKnight(user) then
		return false
	end
	if user.job == cygnus.noblesse then
		classPick(npc, user)
		return true
	end
	local class = cygnus.classOf(user)
	if class == nil then
		return false
	end
	if user.job == class.firstJob then
		neinheartFirstJob(npc, user, class)
	elseif cygnus.nextJob.third[user.job] ~= nil then
		neinheartSecondJob(npc, user)
	elseif cygnus.nextJob.fourth[user.job] ~= nil then
		neinheartThirdJob(npc, user)
	else
		npc:sayOk("Can you do what's required for the sake of the Empress? I expect no less from a Chief Knight.")
	end
	return true
end

local function offerBookOfAncient(npc: Npc, quest: Quest)
	npc:sayNext("I found this ancient tome while on my daily patrol of the library shelves. I recognized that the text on it was important, thanks to my Psychic Book-reading Powers. I contacted the Cygnus Knights at once, via carrier pigeon, of course.")
	if not npc:askAccept("I'm safeguarding the book in my Top Secret Super Safe Room. It's just over there. Please take it and deliver it to Neinheart.") then
		npc:sayOk("But the world is relying on me... us! I mean, us!")
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("Hmm, the young knight does not seem ready for this.")
		return
	end
	npc:sayOk("I have to get back to my ultra-important task of reading, organizing, and shelving books, all at super sonic speeds, of course. I'll entrust this matter to you!\n\n(Enter the secret room through the small door at the top right of the Library.)")
end

-- Wiz the Librarian (2040052, Npc.wz script library): the end of 20880 and 20881
function cygnus.wiz(npc: Npc, user: User): boolean
	local mission = user:quest(cygnus.quest.secretMission)
	local book = user:quest(cygnus.quest.bookOfAncient)
	if mission.state == cygnus.kStarted then
		npc:sayNext("Ah, a Cygnus Knight enters the presence of this humble yet wise-and-powerful librarian...")
		npc:sayNextPrev("Is the young knight a lover of books? Indeed, the young knight is! Wiz the Librarian senses this at once with his laser-sharp book-loving skills!")
		if not mission:complete(npc.id) then
			npc:sayOk("Hmm, the young knight does not seem ready for this.")
			return true
		end
		npc:sayNext("If the young knight will please wait just a moment...")
	end
	if book.state == cygnus.kNotStarted and book:canStart(npc.id) then
		offerBookOfAncient(npc, book)
		return true
	end
	if book.state == cygnus.kStarted or isStarted(user, cygnus.quest.closeCall) then
		if npc:askYesNo("Have the book-hating gremlins got to you?! The secret room is behind the small door at the top right of the Library. Shall Wiz show the young knight in?") then
			user:createInstance(cygnus.event.secretLibrary, cygnus.field.secretLibrary)
		end
		npc:sayOk("Enter the small door at the top right of the Library to enter the secret room!")
		return true
	end
	return false
end

-- Into the Secret Library (922030400): a private copy while 20881 or 20882 runs
function cygnus.enterSecretLibrary(user: User): boolean
	if not isStarted(user, cygnus.quest.bookOfAncient) and not isStarted(user, cygnus.quest.closeCall) then
		return false
	end
	user:createInstance(cygnus.event.secretLibrary, cygnus.field.secretLibrary)
	return true
end

-- The start script of 20882: the Black Wings come for the book
function cygnus.closeCall(npc: Npc, user: User, quest: Quest)
	if quest.state == cygnus.kCompleted then
		npc:sayOk("(The writing is indecipherable.)", player)
		return
	end
	if quest.state == cygnus.kNotStarted then
		npc:sayNext("(What kind of book is this... It is written in letters I have never seen before.)", player)
		npc:sayNextPrev("(But it still looks like something important. I should bring it back to Ereve.)", player)
		if not npc:askAccept("(...!? Someone is here. The Black Wings are after the book! I have to protect it!)", player) then
			npc:sayOk("(I should get ready before I take the book.)", player)
			return
		end
		if not quest:start(npc.id) then
			npc:sayOk("(I cannot take the book right now.)", player)
			return
		end
	end
	if user.instanceId == cygnus.kSharedInstance then
		user:createInstance(cygnus.event.secretLibrary, cygnus.field.secretLibrary)
	end
	user:warp(cygnus.field.secretLibrary)
end

-- The Old Book (1104302) in the Secret Library: the end of 20881, then 20882
function cygnus.oldBook(npc: Npc, user: User): boolean
	local book = user:quest(cygnus.quest.bookOfAncient)
	local closeCall = user:quest(cygnus.quest.closeCall)
	if book.state == cygnus.kStarted then
		npc:sayNext("(In the secret room, you find the old book that Wiz mentioned.)", player)
		if not book:complete(npc.id) then
			npc:sayOk("(The writing is indecipherable.)", player)
			return true
		end
	end
	if closeCall.state == cygnus.kNotStarted and closeCall:canStart(npc.id) then
		cygnus.closeCall(npc, user, closeCall)
		return true
	end
	if closeCall.state == cygnus.kStarted then
		if user.field:mobCount(cygnus.mob.henchman) > 0 then
			npc:sayOk("(The Black Wings are still here. I have to defeat them and protect the book!)", player)
			return true
		end
		npc:sayOk("(The book is safe for now. Someone is coming...)", player)
		return true
	end
	return false
end

local function offerKnightsValor(npc: Npc, user: User, quest: Quest)
	npc:sayNext("I'm glad ol' Wiz wasn't here. I would hate to see that poor, powerless librarian hurt himself.")
	npc:sayNextPrev("Yer stronger than ye were when I last saw ye. Those goons didn't stand a chance against ye. ")
	if not npc:askAccept("Take that ol' book to Neinheart. He's getting ants in his pants waitin' for it.\r\n\r\n#e(You will be moved to Ereve after you accept.)#n") then
		npc:sayOk("Have ye forgotten yer mission? Then I'll kindly remind ye. Take the book to Ereve, if ye don't mind.")
		return
	end
	npc:sayNext("Thank ye kindly for all ye've done. Now, to Neinheart! I should be gettin' back as well.")
	if not quest:start(npc.id) then
		npc:sayOk("Show me what ye can do!")
		return
	end
	user:warp(cygnus.field.ereve)
end

-- The Cygnus Chief Knight (1104303), spawned once the henchmen fall: the end of 20882, then 20883
function cygnus.bookChiefKnight(npc: Npc, user: User): boolean
	local closeCall = user:quest(cygnus.quest.closeCall)
	local valor = user:quest(cygnus.quest.knightsValor)
	if closeCall.state == cygnus.kStarted then
		if user.field:mobCount(cygnus.mob.henchman) > 0 then
			npc:sayOk("Show me what ye can do!")
			return true
		end
		npc:sayNext("Yarrr! Looks like I made it just in time! There's nothin' that tickles me more than a good battle!")
		if not closeCall:complete(npc.id) then
			npc:sayOk("Show me what ye can do!")
			return true
		end
	end
	if valor.state == cygnus.kNotStarted and valor:canStart(npc.id) then
		offerKnightsValor(npc, user, valor)
		return true
	end
	if valor.state == cygnus.kStarted then
		if npc:askYesNo("I believe Neinheart awaits ye in Ereve. Shall I send ye there?") then
			user:warp(cygnus.field.ereve)
		end
		npc:sayOk("I believe Neinheart awaits ye in Ereve.")
		return true
	end
	return false
end

-- The start script of 20891: the minion vanishes, and so does the knight
function cygnus.darkPlace(npc: Npc, user: User, quest: Quest)
	if quest.state == cygnus.kCompleted then
		npc:sayOk("Anything to resurrect him...")
		return
	end
	if quest.state == cygnus.kNotStarted then
		npc:sayNext("Anything to resurrect him...")
		if not npc:askAccept("(That must be one of the Black Wings! I have to catch it before it gets away!)", player) then
			npc:sayOk("(I should get ready first.)", player)
			return
		end
		if not quest:start(npc.id) then
			npc:sayOk("(It is too far away to reach.)", player)
			return
		end
	end
	user:warp(cygnus.field.darkPlace)
end

-- Wightmare (1104300) at the Grave of a Wrecked Ship: the end of 20890, then 20891
function cygnus.wightmare(npc: Npc, user: User): boolean
	local darkSea = user:quest(cygnus.quest.darkSea)
	local darkPlace = user:quest(cygnus.quest.darkPlace)
	if darkSea.state == cygnus.kStarted then
		npc:sayNext("He'll be back soon!")
		if not darkSea:complete(npc.id) then
			npc:sayOk("Anything to resurrect him...")
			return true
		end
	end
	if darkPlace.state == cygnus.kNotStarted and darkPlace:canStart(npc.id) then
		cygnus.darkPlace(npc, user, darkPlace)
		return true
	end
	return false
end

-- Hawkeye (1102112) at the Grave of a Wrecked Ship: the end of 20891 and the way home
function cygnus.wreckHawkeye(npc: Npc, user: User): boolean
	if user.fieldId ~= cygnus.field.wreckedShip then
		return false
	end
	local darkPlace = user:quest(cygnus.quest.darkPlace)
	if darkPlace.state ~= cygnus.kStarted then
		return false
	end
	if darkPlace.record ~= cygnus.darkPlaceRecord then
		npc:sayOk("Ye look like ye've seen a ghost, matey. What happened to ye?")
		return true
	end
	npc:sayNext("#h0#? Are ye okay?")
	npc:sayNextPrev("Hawkeye? Is that you? Something really strange just happened to me...", player)
	npc:sayNextPrev("Ye were knocked out cold when I found ye here. Do ye remember anythin' at all?")
	npc:sayNextPrev("The Black Wings! They were here! When I reached out to grab one, I was... I was whisked away someplace!", player)
	if not npc:askAccept("Aye, that be a strange tale. Better let ol' Neinheart know about it. Ye go on back to Ereve. I'll look around here some more. Best not waste too much time. Neinheart ain't known for his patience.\r\n(You will be moved to Ereve after you accept.)") then
		npc:sayOk("Best not waste too much time. Neinheart ain't known for his patience.")
		return true
	end
	if not darkPlace:complete(npc.id) then
		npc:sayOk("Ye look like ye've seen a ghost, matey. What happened to ye?")
		return true
	end
	user:warp(cygnus.field.ereve)
	return true
end

-- The start script of 20893: the report, and the Empress's dream
function cygnus.enterNightmare(npc: Npc, user: User, quest: Quest)
	if quest.state == cygnus.kCompleted then
		npc:sayOk("Welcome to Ereve.")
		return
	end
	if quest.state == cygnus.kNotStarted then
		if not npc:askAccept("(The Empress is fast asleep. I should quietly place Neinheart's report next to her.)", player) then
			npc:sayOk("(I'll come back with the report later.)", player)
			return
		end
		if not quest:start(npc.id) then
			npc:sayOk("(I'll come back with the report later.)", player)
			return
		end
	elseif not npc:askYesNo("(The Empress is having another one of her nightmares. Enter her dream and help her?)", player) then
		npc:sayOk("(I'll let her rest for now.)", player)
		return
	end
	user:createInstance(cygnus.event.nightmare, cygnus.field.nightmare)
end

local function finishNightmare(npc: Npc, quest: Quest): boolean
	npc:sayNext("Thank you for waking me from my slumber. I was having the most horrendous nightmare...")
	npc:sayNextPrev("Was it the Black Mage and his loonies? Don't you worry, Empress, your trusty knights have got it covered!", player)
	npc:sayNextPrev("I wish to help you, but I am not yet strong enough... ")
	npc:sayNextPrev("Don't say that! You're a huge help! You're our Empress!", player)
	npc:sayNextPrev("Please don't share my doubts with the other knights... or with Neinheart. They'll only worry needlessly. As for Shinsoo... Ah, nevermind.")
	return quest:complete(npc.id)
end

-- The start script of 20894: the 4th job by the next-job table
function cygnus.appointChiefKnight(npc: Npc, user: User, quest: Quest)
	local nextJob = cygnus.nextJob.fourth[user.job]
	if nextJob == nil then
		npc:sayOk("Become a knight of courage and wisdom, and hopefully you can slay the Black Mage one day.")
		return
	end
	npc:sayNext("#h0#... What is this?")
	npc:sayNextPrev("This, milady, is Neinheart's report on the activities of the Cygnus Knights.", player)
	npc:sayNextPrev("Haha, is that what Neinheart said? It is a recommendation about you. It's all about how you grew stronger, and everything you have done for the knights...")
	if not npc:askYesNo("In recognition of your efforts, I would like to appoint you as a new Chief Knight of the Cygnus Knights. Will you accept?") then
		npc:sayOk("Please speak to me again when you change your mind.")
		return
	end
	if quest.state == cygnus.kNotStarted and not quest:start(npc.id) then
		npc:sayOk("Please speak to me again when you are ready.")
		return
	end
	if quest.state == cygnus.kStarted and not quest:complete(npc.id) then
		npc:sayOk("Please speak to me again when you are ready.")
		return
	end
	user:setJob(nextJob)
	npc:sayOk("#h0#, with your bravery and courage, from now on you are a Chief Knight. Please use your power to protect Maple World.")
end

export type TitleResult = "given" | "full" | "none"

-- A title quest's start script: the medal once, then the quest completed
function cygnus.recordTitle(user: User, quest: Quest, medal: number): TitleResult
	if quest.state == cygnus.kCompleted then
		return "none"
	end
	local needsMedal = not user:hasItem(medal) and not user:isWearing(medal)
	if needsMedal and not user:canHold(medal) then
		user:message(`Make room in your Equip inventory to receive the <{quest.name}> medal.`)
		return "full"
	end
	if quest.state == cygnus.kNotStarted and not quest:start() then
		return "none"
	end
	if quest.state == cygnus.kStarted and not quest:complete() then
		return "none"
	end
	if needsMedal then
		user:gainItem(medal)
	end
	user:message(`You obtained the <{quest.name}> medal.`)
	return "given"
end

function cygnus.titleMedal(questId: number): number
	for _, title in cygnus.titles do
		if title.quest == questId then
			return title.medal
		end
	end
	error(`quest {questId} is not a Cygnus title quest`)
end

-- Cygnus offers each title quest the knight can take, without the bulb
local function awardTitles(npc: Npc, user: User): boolean
	for _, title in cygnus.titles do
		local quest = user:quest(title.quest)
		if quest.state ~= cygnus.kCompleted and (quest.state == cygnus.kStarted or quest:canStart(npc.id)) then
			local result = cygnus.recordTitle(user, quest, title.medal)
			if result == "full" then
				npc:sayOk(`You have earned the title of #b<{quest.name}>#k. Make room in your Equip inventory for its medal.`)
				return true
			end
			if result == "given" then
				npc:sayOk(`You have earned the title of #b<{quest.name}>#k. Wear its medal with pride.`)
				return true
			end
		end
	end
	return false
end

-- Cygnus (1101000) in Ereve: 20892 to 20894 and the titles
function cygnus.empress(npc: Npc, user: User): boolean
	if not cygnus.isKnight(user) then
		return false
	end
	local report = user:quest(cygnus.quest.returnToEreve)
	local nightmare = user:quest(cygnus.quest.nightmare)
	local appointment = user:quest(cygnus.quest.empressChiefKnight)
	if report.state == cygnus.kStarted then
		npc:sayNext("...")
		npc:sayNextPrev("(The Empress appears to be sleeping.) Empress? Empress... Empress!!", player)
		npc:sayNextPrev("(......)", player)
		if not report:complete(npc.id) then
			npc:sayOk("(The Empress is fast asleep.)", player)
			return true
		end
	end
	if nightmare.state == cygnus.kNotStarted and nightmare:canStart(npc.id) then
		cygnus.enterNightmare(npc, user, nightmare)
		return true
	end
	if nightmare.state == cygnus.kStarted then
		if not nightmare:canComplete(npc.id) then
			cygnus.enterNightmare(npc, user, nightmare)
			return true
		end
		if not finishNightmare(npc, nightmare) then
			npc:sayOk("(The Empress is fast asleep.)", player)
			return true
		end
	end
	local promotes = cygnus.nextJob.fourth[user.job] ~= nil
	if promotes and (appointment.state ~= cygnus.kNotStarted or appointment:canStart(npc.id)) then
		cygnus.appointChiefKnight(npc, user, appointment)
		return true
	end
	return awardTitles(npc, user)
end

-- The Second Drill Hall door (130020000 in01): a private copy during an exam
function cygnus.enterSecondDrillHall(user: User)
	if cygnus.startedExam(user) == nil then
		user:message("Only knights taking the Knighthood Exam may enter the Second Drill Hall.")
		return
	end
	user:createInstance(cygnus.event.secondDrillHall, cygnus.field.secondDrillHall)
end

return cygnus
