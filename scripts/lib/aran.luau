--!strict
-- The Aran line: the Black Road tutorial, the scenes, Snow Island, Rien and Maha's advancements
local aran = {}

aran.kNotStarted = 0
aran.kStarted = 1
aran.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
aran.kSharedInstance = 0
-- Quest.wz 21000 starts only while QR 21002 holds this (Athena's talkHelena writes it)
aran.helenaTalked = "1"
-- QR 21203, read by the 21202 and 21303 start demands: which Mirror Cave test is open
aran.mirrorCaveBlacksmith = "0"
aran.mirrorCaveCliff = "1"
-- QuestEx of Find the Missing Kid 1 (21000) holds the balloons and arrows already shown
aran.onceQuest = 21000
local shown = "1"
-- Tutor hint durations (LP 603 u32 ms)
aran.kTutorHintMs = 7000

aran.job = {
	legend = 2000,
	aran1 = 2100,
	aran2 = 2110,
	aran3 = 2111,
	aran4 = 2112,
}

aran.quest = {
	findTheMissingKid1 = 21000,
	findTheMissingKid2 = 21001,
	helenaRecord = 21002,
	returnOfTheHero = 21010,
	missingWeapon = 21011,
	abilitiesLost = 21012,
	giftForTheHero = 21013,
	lilinsAccount = 21014,
	basicFitness1 = 21015,
	basicFitness2 = 21016,
	basicFitness3 = 21017,
	basicFitnessTest = 21018,
	fiveHeroes = 21100,
	polearmWieldingHero = 21101,
	rightfulOwner = 21200,
	mirrorOfDesire = 21201,
	ultimateWeapon = 21202,
	mirrorCaveRecord = 21203,
	weaponNeverLeaves = 21300,
	catchThatThief = 21301,
	makingRedJade = 21302,
	friendshipWithYeti = 21303,
	weaponStartsAFight = 21400,
	tamingThePolearm = 21401,
	weaponAcknowledges = 21500,
}

aran.field = {
	woundedSoldiersCamp = 914000000,
	readyToLeave = 914000100,
	burningForest1 = 914000200,
	burningForest2 = 914000210,
	burningForest3 = 914000220,
	deadEndForest = 914000300,
	burningForestBack3 = 914000400,
	burningForestBack2 = 914000410,
	burningForestBack1 = 914000420,
	readyToLeaveArk = 914000500,
	scene0 = 914090010,
	scene1 = 914090011,
	scene2 = 914090012,
	scene3 = 914090013,
	handedPoleArmScene = 914090100,
	mahaScene = 914090200,
	poleArmScene = 914090201,
	iceCave = 140090000,
	coldForest1 = 140090100,
	coldForest2 = 140090200,
	coldForest3 = 140090300,
	coldForest4 = 140090400,
	coldForest5 = 140090500,
	dangerousForest = 140010000,
	rien = 140000000,
	snowField3 = 140020200,
	penguinPort = 140020300,
	mirrorCave = 140030000,
	blacksmithsShop = 914021000,
	outsideBlacksmithsShop = 914021010,
	findTheBlackCrow = 914022000,
	razorSharpCliff = 914022100,
	blackCrowsDomain = 914022200,
	battleAgainstMaha = 914020000,
}

aran.npc = {
	athena = 1209000,
	lostKid = 1209006,
	athenaArk = 1209007,
	lilinIceCave = 1202000,
	puka = 1202001,
	puen = 1202002,
	puir = 1202003,
	purun = 1202004,
	putzki = 1202005,
	lilin = 1201000,
	giantPolearm = 1201001,
	maha = 1201002,
	sirBlacksmith = 1203000,
	tititi = 1203001,
}

aran.item = {
	lostChild = 4001271,
	rienRedPotion = 2000022,
	rienBluePotion = 2000023,
	sword = 1302000,
	pieceOfBamboo = 4032309,
	wood = 4032310,
	bambooChair = 3010062,
	signOfAcceptance = 4032311,
	redJade = 4032312,
	stolenRedJade = 4032339,
}

-- The medals of q21101s, q21201e, q21302e and q21401e
aran.medal = {
	awakened = 1142129,
	inMemory = 1142130,
	inMisery = 1142131,
	inHope = 1142132,
}

aran.mob = {
	scarredBear = 9001012,
	thiefCrow = 9001013,
	uncontrollableMaha = 9001014,
}

-- Skill.wz 2000.img tutorial skills: 17 / 18 leaving 914000100, 14 / 15 914000200, 16 914000210
aran.skill = {
	tutorial14 = 20000014,
	tutorial15 = 20000015,
	tutorial16 = 20000016,
	tutorial17 = 20000017,
	tutorial18 = 20000018,
}
aran.tutorialSkills = { 20000014, 20000015, 20000016, 20000017, 20000018 }

-- Map.wz 914000200-220 user/stat, sent as LP 47 while the hero fights the Black Mage's army
aran.burningForestStats = {
	str = 999,
	dex = 999,
	int = 999,
	luk = 999,
	pad = 255,
	acc = 999,
	eva = 999,
	speed = 120,
	jump = 140,
}

local reserved = "Effect/Direction1.img/aranTutorial/"
local guide = "Effect/OnUserEff.img/guideEffect/aranTutorial/"

-- A Direction1.img aranTutorial scene by name ("Scene0", "Trio", "face")
function aran.scenePath(name: string): string
	return reserved .. name
end

-- The male or female copy of a scene: Scene10 / Scene11, Scene20 / Scene21, HandedPoleArm0 / 1
function aran.genderScene(user: User, base: string): string
	return reserved .. base .. (user.gender == 1 and "1" or "0")
end

-- An OnUserEff.img arrow or balloon ("tutorialArrow1", "legendBalloon3")
function aran.guidePath(name: string): string
	return guide .. name
end

function aran.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == aran.kStarted
end

function aran.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == aran.kCompleted
end

-- True the first time a key is asked for, then never again for this character
function aran.firstTime(user: User, key: string): boolean
	if user:questEx(aran.onceQuest, key) == shown then
		return false
	end
	user:quest(aran.onceQuest):setEx(key, shown)
	return true
end

-- An arrow or thought balloon over the hero, once per key
function aran.balloonOnce(user: User, key: string, name: string)
	if aran.firstTime(user, key) then
		user:showAvatarOriented(aran.guidePath(name))
	end
end

-- A field script's private copy: moves the user into its own instance first
function aran.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == aran.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

-- Deletes the tutorial skills: the Ice Cave ends the dream
function aran.forgetTutorialSkills(user: User)
	for _, skill in aran.tutorialSkills do
		user:removeSkill(skill)
	end
end

-- Room for the medal, the quest completed, then the job and the medal
function aran.advance(npc: Npc, user: User, quest: Quest, job: number, medal: number): boolean
	if not user:canExchange({ [medal] = 1 }) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return false
	end
	if quest.state ~= aran.kStarted then
		return false
	end
	if not quest:complete() then
		npc:sayOk("You have not done everything I asked yet.")
		return false
	end
	user:setJob(job)
	user:exchange({ [medal] = 1 })
	return true
end

-- Skill.wz 2000.img gives each tutorial skill one level
aran.tutorialSkillLevel = 1

-- The Dangerous Forest past 140010000, where Puo trains
aran.field.puosForest = 140010100

-- scripts/event/aran_tutorial.luau, the Black Road copy of one new Legend
aran.tutorialEvent = "aran_tutorial"
aran.tutorialFields = {
	914000000,
	914000100,
	914000200,
	914000210,
	914000220,
	914000300,
	914000400,
	914000410,
	914000420,
	914000500,
}

-- Map.wz 914000300 portal sp, next to the Lost Kid
aran.deadEndForestKidPortal = "sp"

-- The fields whose Map.wz user node has a stat entry
local burningForests = { 914000200, 914000210, 914000220 }

function aran.isBurningForest(fieldId: number): boolean
	return table.find(burningForests, fieldId) ~= nil
end

-- True once markSeen ran for the key, without marking it
function aran.hasSeen(user: User, key: string): boolean
	return user:questEx(aran.onceQuest, key) == shown
end

function aran.markSeen(user: User, key: string)
	user:quest(aran.onceQuest):setEx(key, shown)
end

-- A Map.wz Effect.img aran guide across the screen with its notice line, once per key
function aran.attackGuide(user: User, key: string, guideName: string, notice: string)
	if aran.firstTime(user, key) then
		user:screenEffect(`Map/Effect.img/aran/{guideName}`)
		user:message(notice, "notice")
	end
end

return aran
