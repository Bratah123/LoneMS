--!strict
-- Mir's story 22500-22614, the dragon mount line and the Evan medals
local story = {}

story.kNotStarted = 0
story.kStarted = 1
story.kCompleted = 2

story.npc = {
	mir = 1013000,
	camila = 1013201,
	hiver = 1013203,
	afrien = 1205000,
	-- Claudine of the Resistance in the Park corner (22613, 22614)
	claudine = 2159351,
	-- Claudine masked at the end of Hiver's trap (Npc.wz script MaskGirlevan)
	ladyOfMystery = 2159350,
}

story.event = {
	mineTrap = "evan_mine_trap",
}

story.quest = {
	-- Hero's Succession, the level 200 quest that ends at Afrien in the Cave of Silence
	herosSuccession = 22300,
	chiefStansRequest = 22556,
	kidnappingOfCamila = 22557,
	eliminateTheGolems = 22559,
	warningSigns = 22530,
	culpritInTheCave = 22549,
	permissionToJoin = 22566,
	firstMission = 22567,
	secondMission = 22575,
	lostBlackKey = 22577,
	beforeThirdMission = 22581,
	thirdMission = 22582,
	freeSpirits = 22583,
	doorBlocks = 22584,
	shipshape = 22579,
	slumberingDragonIsland = 22580,
	mapOfTurtleIsland = 22587,
	fifthMission = 22588,
	dangerousPremonition = 22589,
	voiceOfTheSleepingDragon = 22590,
	thePast = 22591,
	rage = 22596,
	intoTheMine = 22611,
	ladyOfMystery = 22612,
	sameEnemy = 22613,
	withMorePeople = 22614,
	-- QR 22615: 1 once the Lady of Mystery met the user in Hiver's trap, the 22611 end demand
	mineTrap = 22615,
	unexpectedGift1 = 22607,
	unexpectedGift2 = 22608,
	-- QR 22597: how many of the five Perion Warning Posts 22530 has read
	signsRead = 22597,
	-- QR 22598: 1 once the Golem's Temple door was seen, 2 once Camila is safe
	golemTemple = 22598,
	-- QR 22599: 1 on the island, 2 once the Ice Wall stopped the user
	dragonIsland = 22599,
	-- QR 22600: 1 once the user left the altar cave with the bone offered
	leftTheCave = 22600,
	-- QR 22601: 1 once Afrien showed his memory
	afriensMemory = 22601,
	-- QR 22604: 1 once Hiver showed his true face in the cave
	hiversAmbush = 22604,
	-- QR 22605: 1 once the Gruesome Bone was offered at the altar
	boneOffered = 22605,
	makingASaddle = 22404,
	makingABiggerSaddle = 22407,
	unbreakablePorcelain = 22408,
}

story.field = {
	henesys = 100000000,
	golemTempleEntrance = 100040000,
	golemTempleDoor = 910600000,
	golemDollRoom = 910600010,
	dollCave = 910050300,
	orbisTower16 = 200080600,
	hiddenBrickRoom = 200080601,
	forestOfTheDead = 921110100,
	ludibriumPortal = 220000300,
	blackWingHideout = 922030000,
	deepInsideTheClocktower = 922030002,
	skyTerrace = 922030010,
	safe = 922030020,
	hiversRoom = 922030001,
	pirateHideout = 925110001,
	lithHarbor = 104000000,
	shipToIsland = 200090080,
	shipToLith = 200090090,
	islandShore = 914100000,
	islandForest = 914100010,
	iceWall = 914100020,
	peacefulCave = 914100021,
	altarCave = 914100022,
	ambushCave = 914100023,
	afriensMemory = 900030000,
	seaOfSilence = 923030000,
	redNosePirateDen3 = 251010403,
	pirateTreasureVault = 925110000,
	mineEntrance = 310040200,
	-- Hiver's trap: the Power Plant Lobby copy full of Black Wing Henchmen
	mineTrap = 931050700,
	-- The room past the trap where the Lady of Mystery waits
	mineTrapEnd = 931050701,
	parkCorner = 931050710,
	-- Gelimer's Laboratory behind the Mine, the Black Wing Emblems of 22613
	insideTheLab = 931050720,
}

story.mob = {
	enragedGolem = 9300387,
	gentleman = 9300393,
	blackWingHenchman = 9300392,
}

story.item = {
	letterFromGustav = 4032455,
	rapidGrowthAccelerant = 4034070,
	gruesomeBone = 4032473,
	pouchOfSpirits = 2430032,
	captainAlphasBuckle = 4032476,
	-- The rescued Potter of 22408, carried as an Etc item
	potter = 4032497,
}

-- Making a Bigger Saddle (22407) asks for 2 Captain Alpha's Buckles
story.buckleCount = 2

-- The Perion Warning Posts (1022110) of 22530, one per field
story.warningSignFields = { 102020100, 102020200, 102020300, 102020400, 102020500 }

export type Line = string | { me: string }

function story.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == story.kStarted
end

function story.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == story.kCompleted
end

-- Shows the lines in order, the player speaking the { me = ... } ones
function story.talk(npc: Npc, lines: { Line })
	for index, line in lines do
		if type(line) == "string" then
			if index == 1 then
				npc:sayNext(line)
			else
				npc:sayNextPrev(line)
			end
		elseif index == 1 then
			npc:sayNext(line.me, { playerSpeaks = true })
		else
			npc:sayNextPrev(line.me, { playerSpeaks = true })
		end
	end
end

-- A start script: the lines, the accept question, then the start
function story.offer(npc: Npc, quest: Quest, lines: { Line }, question: string, decline: string): boolean
	story.talk(npc, lines)
	if not npc:askAccept(question) then
		npc:sayOk(decline)
		return false
	end
	if quest.state == story.kNotStarted and not quest:start() then
		npc:sayOk("You cannot take this on right now.")
		return false
	end
	return quest.state == story.kStarted
end

-- A quest that starts and ends in one talk: the lines, the start and the end
function story.talkQuest(npc: Npc, quest: Quest, lines: { Line }, closing: string): boolean
	story.talk(npc, lines)
	if quest.state == story.kNotStarted and not quest:start() then
		npc:sayOk("Let's talk about this later.")
		return false
	end
	if quest.state == story.kStarted and not quest:complete() then
		npc:sayOk("Let's talk about this later.")
		return false
	end
	npc:sayOk(closing)
	return true
end

-- An end script that only completes, with the lines before and the closing after
function story.finish(npc: Npc, quest: Quest, lines: { Line }, closing: string, refusal: string): boolean
	if not quest:canComplete() then
		npc:sayOk(refusal)
		return false
	end
	story.talk(npc, lines)
	if not quest:complete() then
		npc:sayOk(refusal)
		return false
	end
	npc:sayOk(closing)
	return true
end

-- The medal title quests 29934-29940: the medal came with the quest before
function story.recordMedal(quest: Quest)
	if quest.state == story.kNotStarted then
		quest:start()
	end
	if quest.state == story.kStarted then
		quest:complete()
	end
end

-- Mir's shed scale turns into a medal (22602, 22603, 22607, 22608)
function story.giveScale(npc: Npc, user: User, quest: Quest, lines: { Line }, medal: number, closing: string)
	story.talk(npc, lines)
	if not npc:askYesNo("Here you go, master. Take my scale!") then
		npc:sayOk("Huh? You don't want it? I'll keep it for you, then.")
		return
	end
	if not user:hasItem(medal) and not user:canHold(medal) then
		npc:sayOk("Master, wait! Make some room in your Equip inventory first!")
		return
	end
	if quest.state == story.kNotStarted and not quest:start() then
		npc:sayOk("Let's talk about this later.")
		return
	end
	if quest.state == story.kStarted and not quest:complete() then
		npc:sayOk("Let's talk about this later.")
		return
	end
	if not user:hasItem(medal) then
		user:gainItem(medal)
	end
	npc:sayOk(closing, { playerSpeaks = true })
end

type Gift = { quest: number, lines: { Line }, medal: number, closing: string }

-- Unexpected Gift 1 and 2: a new scale for a master whose medal quest 29938 never started
local unexpectedGifts: { Gift } = {
	{
		quest = story.quest.unexpectedGift1,
		lines = {
			"Master, about the scale I gave you before... I think it wasn't a good one. It didn't hold my strength at all.",
			"So I kept a better one for you this time!",
		},
		-- Dragon Master medal, the one 29938 records
		medal = 1142156,
		closing = "(You received #p1013000#'s dragon scale. As you place your hand on the scale, it magically transforms into #i1142156#.)",
	},
	{
		quest = story.quest.unexpectedGift2,
		lines = {
			"Master, I found one more scale with my dragon power in it. It feels stronger than any of the ones before.",
			{ me = "(#p1013000# has grown quite fearsome... I'd better keep pace with him.)" },
		},
		-- Golden Dragon Master medal, the one 29939 records
		medal = 1142157,
		closing = "(You received #p1013000#'s dragon scale. When you touch it, it becomes a golden #i1142157#.)",
	},
}

-- Quest.wz 22607 / 22608 name 1013208, the quest window's Mir, but say to talk to the dragon
function story.giveUnexpectedGift(npc: Npc, user: User, quest: Quest)
	for _, gift in unexpectedGifts do
		if gift.quest == quest.id then
			story.giveScale(npc, user, quest, gift.lines, gift.medal, gift.closing)
			return
		end
	end
	error(`quest {quest.id} is not an Unexpected Gift`)
end

-- Mir's click: the first Unexpected Gift that can start, true when one ran
function story.offerUnexpectedGift(npc: Npc, user: User): boolean
	for _, gift in unexpectedGifts do
		local quest = user:quest(gift.quest)
		if quest.state == story.kNotStarted and quest:canStart() then
			story.giveScale(npc, user, quest, gift.lines, gift.medal, gift.closing)
			return true
		end
	end
	return false
end

return story
