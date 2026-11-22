--!strict
-- The Demon line: the tutorial in the past and the present, the Resistance arrival and Mastema's advancements of both branches
local demon = {}

demon.kNotStarted = 0
demon.kStarted = 1
demon.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
demon.kSharedInstance = 0
-- The lowest STR, DEX, INT or LUK UserStat::IncBasicStat allows
demon.kMinBasicStat = 4

demon.job = {
	beginner = 3001,
	slayer1 = 3100,
	slayer2 = 3110,
	slayer3 = 3111,
	slayer4 = 3112,
	avenger1 = 3101,
	avenger2 = 3120,
	avenger3 = 3121,
	avenger4 = 3122,
}

demon.quest = {
	objectCheck0 = 23200,
	objectCheck1 = 23201,
	objectCheck2 = 23202,
	objectCheck3 = 23203,
	objectCheck4 = 23204,
	defeatTheGuards = 23205,
	twinRecord = 23206,
	arrivalRecord = 23209,
	strangeBeast = 23210,
	monstersIdentity = 23211,
	contractWithMastema = 23212,
	didItWork = 23213,
	sparring = 23214,
	trueAwakening = 23215,
	sparringTwin = 23218,
	trueAwakeningTwin = 23219,
	loveLost = 23220,
	calmBeforeTheStorm = 23221,
	resistanceAndYou = 23230,
	agilityTraining = 23231,
	attackTraining = 23232,
	enduranceTraining = 23233,
	finalTrainingCourse = 23234,
	furyTraining1 = 23235,
	furyTraining2 = 23236,
	furyTraining3 = 23237,
	blackWingSpy = 23238,
	joiningTheResistance = 23239,
	firstMission = 23240,
	warriorInstructor = 23278,
	demonReborn = 29958,
	darkWarrior = 29959,
	awakenedDemon = 29960,
	darkHero = 29961,
	vengeanceIncarnate = 29962,
	rageAcolyte = 32000,
	furyIncarnate = 32001,
	abyssalAvenger = 32002,
	rageMaster = 32003,
	ultimateAvenger = 32004,
	wildRageLink = 6612,
}

-- Quest.wz 23230 start demand: QR 23209 holds this once the Resistance met the Demon
demon.arrivedRecord = "1"
-- QR 23206, read by 23214 / 23215 ("1") and their twins 23218 / 23219 ("2"), written by gender
demon.twinRecordMale = "1"
demon.twinRecordFemale = "2"

demon.field = {
	logo = 931050310,
	corridor1 = 927000000,
	sceneChange1 = 927000080,
	corridor2 = 927000010,
	sceneChange0 = 924020010,
	childhoodHome = 924020000,
	sceneChange2 = 927000081,
	mainCorridor1 = 927000020,
	mainCorridor2 = 927000070,
	battlePlayback = 931050300,
	extractionRoom1 = 931050000,
	extractionRoom2 = 931050020,
	treatmentRoom = 931050030,
	secretPlaza1 = 931050010,
	jobChangeRoom = 931050040,
	secretPlaza = 310010000,
	trainingRoomEntrance = 310010010,
	trainingRoomA = 310010100,
	trainingRoomB = 310010200,
	trainingRoomC = 310010300,
	trainingRoomD = 310010400,
	trainingRoomStorage = 931050200,
	edelsteinPark2 = 310020100,
	fountain1 = 931050100,
	fountain2 = 931050110,
	alternatePark = 931050120,
	pathOfTime = 220050300,
	templeOfThePast1 = 927000100,
	templeOfThePast2 = 927000110,
	innerscape = 924020020,
}

demon.npc = {
	mastemaHenchman = 2159307,
	arkariumSpeaker = 2159308,
	arkarium = 2159309,
	vonLeon = 2159310,
	orchid = 2159339,
	burntRemains1 = 2159328,
	burntRemains2 = 2159329,
	shinyPendant = 2159330,
	guard1 = 2159340,
	guard2 = 2159341,
	jExtraction = 2159342,
	jTreatment = 2159344,
	blackJack = 2159345,
	ferdi = 2159311,
	elexMeeting = 2159312,
	brighton = 2159313,
	belle = 2159314,
	claudineMeeting = 2159315,
	checky = 2159316,
	claudine = 2151003,
	elex = 2151000,
	elevatorControl = 2151007,
	mastemaCat = 2151009,
	mastema = 2153006,
	mastemaTimeGap = 2159331,
	pastSelf = 2159335,
	mapleMailbox = 9010023,
}

demon.mob = {
	lyka = 9300455,
	blackWingSpy = 9300456,
	strangeMonster = 9001036,
	mastema = 9001038,
	mastemaTwin = 9001037,
	pastSelf1 = 9001039,
	pastSelf1Twin = 9001040,
	pastSelf2 = 9001041,
	pastSelf2Twin = 9001042,
	innerRage = 9001058,
}

demon.item = {
	doomScepter = 1322122,
	forceShield = 1099000,
	forceShieldOfWill = 1099002,
	forceShieldOfAuthority = 1099003,
	forceShieldOfExtremes = 1099004,
	unagi = 2001527,
	blueRavager = 1232001,
	avengerForceShield = 1099006,
	avengerForceShieldOfWill = 1099007,
	avengerForceShieldOfAuthority = 1099008,
	avengerForceShieldOfExtremes = 1099009,
}

-- The medals the advancement scripts grant: no Act.img gives them
demon.medal = {
	demonReborn = 1142341,
	darkWarrior = 1142342,
	awakenedDemon = 1142343,
	darkHero = 1142344,
	vengeanceIncarnate = 1142345,
	rageAcolyte = 1142553,
	furyIncarnate = 1142554,
	abyssalAvenger = 1142555,
	rageMaster = 1142556,
	ultimateAvenger = 1142557,
}

export type Gear = { medal: number, shield: number }

-- Each advancement by the job it starts from: the next job, its medal and its Force Shield
local advancements: { [number]: { job: number, medal: number, shield: number } } = {
	[demon.job.slayer1] = { job = demon.job.slayer2, medal = demon.medal.darkWarrior, shield = demon.item.forceShieldOfWill },
	[demon.job.slayer2] = { job = demon.job.slayer3, medal = demon.medal.awakenedDemon, shield = demon.item.forceShieldOfAuthority },
	[demon.job.slayer3] = { job = demon.job.slayer4, medal = demon.medal.darkHero, shield = demon.item.forceShieldOfExtremes },
	[demon.job.avenger1] = { job = demon.job.avenger2, medal = demon.medal.furyIncarnate, shield = demon.item.avengerForceShieldOfWill },
	[demon.job.avenger2] = { job = demon.job.avenger3, medal = demon.medal.abyssalAvenger, shield = demon.item.avengerForceShieldOfAuthority },
	[demon.job.avenger3] = { job = demon.job.avenger4, medal = demon.medal.rageMaster, shield = demon.item.avengerForceShieldOfExtremes },
}

-- The job an advancement from this job leads to, or nil at the last one
function demon.nextJob(job: number): number?
	local row = advancements[job]
	return if row ~= nil then row.job else nil
end

-- The medal and the Force Shield the advancement from this job grants
function demon.gear(job: number): Gear?
	local row = advancements[job]
	if row == nil then
		return nil
	end
	return { medal = row.medal, shield = row.shield }
end

-- The medal title quests of the Demon Avenger (32000-32004) with the medal each records
demon.avengerTitles = {
	[demon.quest.rageAcolyte] = { medal = demon.medal.rageAcolyte, name = "Rage Acolyte" },
	[demon.quest.furyIncarnate] = { medal = demon.medal.furyIncarnate, name = "Fury Incarnate" },
	[demon.quest.abyssalAvenger] = { medal = demon.medal.abyssalAvenger, name = "Abyssal Avenger" },
	[demon.quest.rageMaster] = { medal = demon.medal.rageMaster, name = "Rage Master" },
	[demon.quest.ultimateAvenger] = { medal = demon.medal.ultimateAvenger, name = "Ultimate Avenger" },
} :: { [number]: { medal: number, name: string } }

-- Skill.wz 3001.img: each has one level
demon.skill = {
	demonWings = 30011109,
	darkWinds = 30010110,
	demonicBlood = 30010185,
	curseOfFury = 30010111,
	herosEcho = 30011005,
	wildRage = 30010241,
}
demon.skillLevel = 1
-- Taught at 927000000, kept after the tutorial
demon.pastSkills = { 30011109, 30010110, 30010185 }
-- Taught at 927000020 for the Lyka fight and removed by q23205e
demon.lykaSkills = { 30010166, 30011167, 30011168, 30011169, 30011170 }

-- The 1st job: Curse of Fury, the Doom Scepter, the medal and 30 Unagi; demon.wearShield puts on the Force Shield
demon.firstJobGifts = {
	[1322122] = 1,
	[1142341] = 1,
	[2001527] = 30,
}

-- The Demon Avenger's 1st job: the Blue Ravager, the medal and 30 Unagi; demon.wearShield puts on the Force Shield
demon.avengerFirstJobGifts = {
	[1232001] = 1,
	[1142553] = 1,
	[2001527] = 30,
}

-- Force Shields below level 100 are Character.wz unchangeable: the client cannot take one off or wear over it,
-- so each new one replaces the worn one in place. Into the inventory only if that fails
function demon.wearShield(user: User, shield: number)
	if not user:wearNewEquip(shield) then
		user:exchange({ [shield] = 1 })
	end
end

-- UI.wz UIWindow2.img selectMenuDlg/1, demonUI: the Avenger and Slayer cards
demon.pathMenu = 1
-- CSelectMenuDlg::OnCreate 0xC4C320 button i answers i: bt/0 the Avenger card, bt/1 the Slayer card
demon.avengerCard = 0
demon.slayerCard = 1

-- scripts/event names
demon.event = {
	past = "demon_tutorial_past",
	present = "demon_tutorial_present",
	strangeBeast = "demon_strange_beast",
	mastemaSpar = "demon_mastema_spar",
	spy = "demon_spy",
	pastSelf = "demon_past_self",
	innerRage = "demon_inner_rage",
}

demon.pastFields = {
	927000000,
	927000080,
	927000010,
	924020010,
	924020000,
	927000081,
	927000020,
	927000070,
}

demon.presentFields = {
	931050300,
	931050000,
	931050020,
	931050030,
	931050010,
	931050040,
}

-- Map.wz user/stat of the past fields, sent as LP 47; only the speed differs per field
local pastSpeed = {
	[927000000] = 80,
	[927000080] = 80,
	[927000010] = 100,
	[924020010] = 100,
	[924020000] = 100,
	[927000081] = 80,
	[927000020] = 123,
	[927000070] = 123,
}

function demon.pastStats(fieldId: number)
	local speed = pastSpeed[fieldId]
	if speed == nil then
		return nil
	end
	return {
		str = 999,
		dex = 999,
		int = 999,
		luk = 999,
		pad = 255,
		mad = 0,
		acc = 999,
		eva = 999,
		jump = 140,
		speed = speed,
	}
end

function demon.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == demon.kStarted
end

function demon.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == demon.kCompleted
end

-- A new Demon, still job 3001: the only character the tutorial fields play for
function demon.isTutorialDemon(user: User): boolean
	return user.job == demon.job.beginner
end

local slayerJobs = { 3100, 3110, 3111, 3112 }
local avengerJobs = { 3101, 3120, 3121, 3122 }

-- A Demon Slayer from the 1st job on (3100-3112), not a Demon Avenger
function demon.isSlayer(user: User): boolean
	return table.find(slayerJobs, user.job) ~= nil
end

-- A Demon Avenger (3101-3122)
function demon.isAvenger(user: User): boolean
	return table.find(avengerJobs, user.job) ~= nil
end

-- A Demon past the 1st job choice, of either branch: the Resistance arrival and 23210-23214 hold both
function demon.isDemon(user: User): boolean
	return demon.isSlayer(user) or demon.isAvenger(user)
end

-- Every AP back to free: STR, DEX, INT and LUK down to 4, for the Avenger to put into Max HP
function demon.freeAp(user: User)
	local freed = 0
	local str = user.str - demon.kMinBasicStat
	if str > 0 and user:gainStr(-str) then
		freed += str
	end
	local dex = user.dex - demon.kMinBasicStat
	if dex > 0 and user:gainDex(-dex) then
		freed += dex
	end
	local int = user.int - demon.kMinBasicStat
	if int > 0 and user:gainInt(-int) then
		freed += int
	end
	local luk = user.luk - demon.kMinBasicStat
	if luk > 0 and user:gainLuk(-luk) then
		freed += luk
	end
	if freed > 0 then
		user:gainAp(freed)
	end
end

-- A field script's private copy: moves the user into its own instance first
function demon.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == demon.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- QuestEx of Object Check 0 (23200) holds the scene steps a replay of the tutorial needs
local stepQuest = 23200

function demon.step(user: User, key: string): string
	return user:questEx(stepQuest, key)
end

function demon.setStep(user: User, key: string, value: string)
	user:quest(stepQuest):setEx(key, value)
end

-- The blocked helpers 23200-23205 start and end from the scenes; a completed one stays completed
function demon.startHelper(user: User, questId: number)
	local helper = user:quest(questId)
	if helper.state == demon.kNotStarted then
		helper:forceStart()
	end
end

function demon.finishHelper(user: User, questId: number)
	local helper = user:quest(questId)
	if helper.state == demon.kStarted then
		helper:forceComplete()
	end
end

-- The first NPC of that template here, spawned once and shown even when Npc.wz hides it
function demon.spawnNpc(field: Field, templateId: number, x: number, y: number, flip: boolean?): number
	local objectId = field:findNpc(templateId)
	if objectId == 0 then
		objectId = field:spawnNpc(templateId, x, y, { flip = flip })
	end
	field:npcShow(objectId, true)
	return objectId
end

function demon.removeNpc(field: Field, templateId: number)
	local objectId = field:findNpc(templateId)
	if objectId ~= 0 then
		field:removeNpc(objectId)
	end
end

-- The QR 23206 value of this Demon: the twin quests split by gender
function demon.twinRecord(user: User): string
	return if user.gender == 1 then demon.twinRecordFemale else demon.twinRecordMale
end

function demon.ensureTwinRecord(user: User)
	local record = user:quest(demon.quest.twinRecord)
	local value = demon.twinRecord(user)
	if record.record ~= value then
		record:setRecord(value)
	end
end

-- 23214 or its twin 23218, 23215 or its twin 23219, by the twin record
function demon.sparringQuest(user: User): number
	return if demon.twinRecord(user) == demon.twinRecordFemale then demon.quest.sparringTwin else demon.quest.sparring
end

function demon.awakeningQuest(user: User): number
	return if demon.twinRecord(user) == demon.twinRecordFemale
		then demon.quest.trueAwakeningTwin
		else demon.quest.trueAwakening
end

-- LP 828 to this Demon only: the Mastemas are Npc.wz hide NPCs in shared fields
function demon.showMastema(user: User, templateId: number)
	user:showNpc(templateId, true)
end

-- From one of the step's jobs: room for the medal and the shield, the quest completed, then the next job and the gifts
function demon.advance(npc: Npc, user: User, quest: Quest, fromJobs: { number }): boolean
	local row = advancements[user.job]
	if row == nil or table.find(fromJobs, user.job) == nil then
		npc:sayOk("You are not on the path for this yet.")
		return false
	end
	local gifts = { [row.medal] = 1 }
	if not user:canExchange(gifts) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return false
	end
	if quest.state ~= demon.kStarted then
		return false
	end
	if not quest:complete(npc.id) then
		npc:sayOk("You have not done everything yet.")
		return false
	end
	user:setJob(row.job)
	user:exchange(gifts)
	demon.wearShield(user, row.shield)
	return true
end

return demon
