--!strict
-- The Shade (client: Hidden, EunWol) line's ids and quest helpers
local shade = {}

shade.kNotStarted = 0
shade.kStarted = 1
shade.kCompleted = 2

shade.job = {
	jr = 2005,
	first = 2500,
	second = 2510,
	third = 2511,
	fourth = 2512,
}

-- Quest.wz lvmin of 38031 (the step after the 2nd job), 38074 and 38072
shade.level = {
	secondJob = 30,
	thirdJob = 60,
	fourthJob = 100,
	tutorialEnd = 10,
}

shade.quest = {
	-- Tutorial and Fox Point Village
	humanLegs = 38000,
	strangeLand = 38001,
	newName = 38002,
	neighborhood = 38003,
	foxGodBlessing = 38004,
	hunting1 = 38005,
	hunting2 = 38006,
	hunting3 = 38007,
	foxGift = 38008,
	thankYou = 38009,
	giftThatCounts = 38010,
	whatDidYouDo = 38011,
	pawStamps = 38012,
	timberStamp = 38013,
	compassStamp = 38014,
	patienceStamp = 38015,
	brookStamp = 38016,
	honoraryFox = 38017,
	sniffsGift = 38018,
	rain = 38019,
	badOmen = 38020,
	badSigns = 38021,
	tigerProposal = 38022,
	foxyMedal = 38023,
	downLow = 38024,
	tumbleweed = 38025,
	atEase = 38026,
	markOfFriendship = 38027,
	farewell = 38028,
	pantheon = 38029,
	theReturn = 38030,
	-- Maple World
	chiefStan = 38031,
	stanMap = 38032,
	youngAthena = 38033,
	differentTime = 38034,
	rebuilding = 38035,
	bowmanSchool = 38036,
	evanCave = 38037,
	meetingEvan = 38038,
	letterAcrossAges = 38039,
	shadyBeach = 38040,
	elluel = 38041,
	mercedesSeat = 38042,
	wellMetMercedes = 38043,
	fountainWater = 38044,
	philius = 38045,
	lilin = 38046,
	boat = 38047,
	snowballs = 38048,
	igloos = 38049,
	reunionAran = 38050,
	phantomHideaway = 38051,
	ariantVault = 38052,
	leafreVault = 38053,
	phantomFight = 38054,
	phantom = 38055,
	grendel = 38056,
	girlWhoKnowsLuminous = 38057,
	luminousReunion = 38058,
	-- The return
	everybodyKnows = 38060,
	forgotten = 38061,
	nothingRemains = 38062,
	lastGift = 38063,
	inescapableCycle = 38064,
	whereItStarted = 38065,
	foreignerAtHome = 38066,
	tracesBlackMage = 38067,
	brokenSeal = 38068,
	longNightmare = 38069,
	unknown38070 = 38070,
	unknown38071 = 38071,
	allRecords = 38072,
	noLookingBack = 38073,
	mostImportant1 = 38074,
	mostImportant2 = 38075,
	mostImportant3 = 38076,
	evenIfYouForget = 38077,
	meetingEmpress = 38078,
	ellinelAcademy = 38079,
	-- Fox Tree spiritual power lessons
	spiritualPower1 = 38996,
	spiritualPower2 = 38997,
	spiritualPower3 = 38998,
}

-- Quest ids that are only records: no Quest.wz entry, set with quest:setRecord
shade.record = {
	-- Tutorial checkpoint: "1" after the Void Priests, "2" after the kits
	tutorial = 38900,
	-- Tutorial hub step: "2" after the Black Mage, "3" after the seals
	tutorialHub = 38907,
	-- The Riena Strait igloo penguin the client shows (values 1-6)
	penguin = 38905,
	-- Written when Fox Trot is cast during 38997 (game/skill/heroes/shade)
	foxTrotUsed = 38999,
	-- The Elluel dream: 1 every elf dreams, 2-4 one awake each, 5 all awake
	elfDream = 38904,
}

-- Quest.wz quests whose in-progress state shows a Map.wz layer
shade.layer = {
	tattoo = 38901,
	cursedSky = 38902,
	sunShower = 38903,
}

shade.field = {
	-- Tutorial
	templeHub = 927030050,
	templeEntrance = 927030000,
	templeCorridor = 927030010,
	blackMageTemple = 927030020,
	decorativeMap = 927030030,
	sealingTemple = 927030040,
	consciousness = 940200000,
	foxTreeTutorial = 940200010,
	foxPointPath = 940200060,
	-- Fox Point Village
	foxPoint = 410000000,
	shadeHouse = 410000001,
	foxTree = 410000002,
	foxTreeScene = 940200011,
	farewellScene = 940200020,
	rainScene = 940200030,
	nearTown1 = 940200040,
	nearTown2 = 940200050,
	pantheon = 400000000,
	greatTemple = 400000001,
	-- Maple World
	henesys = 100000000,
	bowmanSchool = 100000201,
	snowyForest = 914100011,
	sixPath = 104020000,
	shadyBeachBase = 120041900,
	hardwaveBeach = 120041800,
	shadyBeach = 914200000,
	closeToSky = 101020200,
	elluel = 101050000,
	fairyFountain = 101050020,
	elluelDream = 910150300,
	royalChamberDream = 910150301,
	penguinPort = 140020300,
	strait = 914050000,
	straitIsland = 914050001,
	snowball = 914050002,
	igloos = 914050007,
	orbisVaultEntrance = 915020000,
	orbisVault = 915020001,
	ariantVault = 915020100,
	ariantRoom = 915020101,
	leafreVault = 915020200,
	leafreRoom = 915020201,
	phantomRoom = 915020202,
	orbisVaultExit = 200020001,
	magicLibrary = 101000003,
	ellinia = 101000000,
	forestEdge = 910141100,
	forest = 910141101,
	laniaHome = 910141110,
	-- 3rd job, the return, 4th job
	desolateMoor = 211060000,
	castleEntrance = 921110300,
	castleWall = 921110301,
	threeDoors = 270000000,
	timeLane = 270000100,
	antechamber = 927030060,
	innerTemple = 927030070,
	grandAthenaeum = 302000000,
	northForest = 101030000,
}

shade.npc = {
	-- Tutorial
	phantomTuto = 2159439,
	aranTuto = 2159441,
	freudTuto = 2159445,
	blackMage = 2159446,
	demonSlayerTuto = 2159447,
	sealStone = 2159448,
	eunWol = 2159449,
	luminousTuto = 2159467,
	moonbeamKit = 3002100,
	-- Fox Point Village
	moonbeam = 3002000,
	lumps = 3002001,
	sally = 3002002,
	sniffs = 3002003,
	twitch = 3002004,
	silver = 3002005,
	compass = 3002006,
	timber = 3002007,
	brook = 3002008,
	patience = 3002009,
	tumbleweed = 3002010,
	foxGift = 3002013,
	souffle = 3002014,
	foxGod = 3002015,
	moonbeamTree = 3002101,
	moonbeamFarewell = 3002103,
	tiger = 3002104,
	sceneFox = 3002105,
	sceneFox2 = 3002106,
	cartalion = 3000000,
	interdimensionalPortal = 3000012,
	-- Maple World
	chiefStan = 1012003,
	athena = 1012100,
	mingMing = 1012106,
	camila = 1012108,
	jay = 1012109,
	bruce = 1012111,
	evan = 2159451,
	shadyBeachBottle = 2159452,
	lilin = 2159453,
	bigPenguin = 2159454,
	aran = 2159457,
	igloo1 = 2159458,
	igloo2 = 2159459,
	igloo3 = 2159460,
	treasureChest = 2159461,
	guardioso = 2159462,
	phantom = 2159463,
	lania = 2159464,
	laniaHome = 2159465,
	luminous = 2159440,
	philius = 2159470,
	danika = 2159471,
	astilda = 2159472,
	moonie = 2159476,
	mercedes = 2159480,
	fountainPillar = 1033220,
	grendel = 1032001,
	puro = 1200003,
	dimensionGate = 1002105,
	-- 3rd job, the return, 4th job
	templeKeeper = 2140000,
	brokenSealStone = 2159468,
	thales = 2500002,
	cygnus = 1101000,
	fanzy = 1040002,
	dimensionalMirror = 9010022,
}

shade.mob = {
	tutorialCaterpillar = 9300877,
	oldTiger = 9300810,
	tigerChief = 9300811,
	masterThiefPhantom = 9300872,
	lupin = 9300873,
	omen = 9300874,
	masterOmen = 9300875,
}

shade.reactor = {
	realTimeCapsule = 2119007,
	fakeTimeCapsule = 2119008,
}

shade.item = {
	brownRiceCake = 4033998,
	altairShoes = 1072892,
	altairHairTie = 1004037,
	altairRobe = 1050306,
	altairGloves = 1082572,
	blueFoxMarble = 1353100,
	foxyMedal = 1142671,
	pantheonReturnScroll = 2432316,
	stanMap = 4034060,
	glassBottle = 4034061,
	fountainWater = 4034075,
}

shade.skill = {
	swiftStrike = 25001000,
	flashFist = 25001002,
	foxTrot = 20051284,
	spiritBond1 = 20050285,
	willOfAlliance = 20050190,
	heroesEcho = 20051005,
	-- Riena Skiff, the ridingField of 914050000
	rienaSkiff = 80001298,
}

-- Swift Strike, Flash Fist: Skill.wz maxLevel
shade.skillMaster = 25

-- Sound/Field.img/eunwolTuto/<name>
function shade.sound(name: string): string
	return "eunwolTuto/" .. name
end

shade.effect = {
	hubScene0 = "Effect/Direction15.img/eunwolTutorial/Scene0",
	hubScene1 = "Effect/Direction15.img/eunwolTutorial/Scene1",
	enter = "Map/Effect2.img/eunwol/enter",
	meetFox = "Map/Effect2.img/eunwol/meetfox",
	goFoxVillage = "Map/Effect2.img/eunwol/gofoxvillage",
	tattoo = "Effect/Direction15.img/effect/story/tatoo/0",
	picture = "Effect/Direction15.img/effect/story/picture/0",
	lucid = "Effect/Direction15.img/effect/story/lucid/0",
}

-- The EXP a script pays: QuestInfo rewardSummary, the acts give none
shade.exp = {
	[38004] = 600,
	[38008] = 1200,
	[38011] = 1800,
	[38014] = 2800,
	[38018] = 3000,
	[38021] = 5000,
	[38022] = 5000,
	[38023] = 4000,
	[38027] = 6000,
	[38037] = 6000,
	[38039] = 7000,
	[38040] = 7000,
	[38047] = 20000,
	[38048] = 20000,
	[38049] = 20000,
	[38051] = 20000,
	[38052] = 20000,
	[38066] = 40000,
	[38069] = 100000,
	[38996] = 700,
	[38997] = 700,
}

-- The record value a script step writes and the end demand reads
shade.clear = "clear"

function shade.isShade(user: User): boolean
	return user.job == shade.job.jr or math.floor(user.job / 100) == 25
end

-- A Shade past the 2005 tutorial job
function shade.isAdvanced(user: User): boolean
	return math.floor(user.job / 100) == 25
end

-- Pays the quest's script EXP; the caller completes it in the same step
function shade.payExp(user: User, questId: number)
	local amount = shade.exp[questId]
	if amount ~= nil then
		user:gainExp(amount, true)
	end
end

-- Completes the quest (its act runs) and pays its EXP, false on a refusal
function shade.forceCompleteAndPay(user: User, questId: number): boolean
	local quest = user:quest(questId)
	if quest.state ~= shade.kStarted then
		return false
	end
	if not quest:forceComplete() then
		return false
	end
	shade.payExp(user, questId)
	return true
end

-- Writes a record-only quest's value (shade.record), sent as LP 58 type 1
function shade.setRecord(user: User, recordId: number, value: string)
	user:quest(recordId):setRecord(value)
end

function shade.getRecord(user: User, recordId: number): string
	return user:quest(recordId).record
end

return shade
