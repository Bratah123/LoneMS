--!strict
-- The Phantom line: the airship and Ereve tutorial, Lumiere, and the Orbis, Ariant and Leafre vaults
local direction = require("lib/direction")

local phantom = {}

phantom.kNotStarted = 0
phantom.kStarted = 1
phantom.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
phantom.kSharedInstance = 0
-- The value every infoNumber record of the line's complete demands asks for
phantom.recordDone = "1"
-- Lumiere's 1st job starts the Phantom at this level
phantom.kFirstJobLevel = 10
-- Skill.wz 2003.img: every beginner skill of the line has one level
phantom.kBeginnerSkillLevel = 1
-- The Power Elixirs the 1st job gives
phantom.kFirstJobElixirs = 50
-- Ten minutes inside a vault, then back out to the field it was entered from
phantom.kVaultSeconds = 10 * 60
-- Map.wz: the vault entrances share one floor, foothold 4 at y 182
phantom.kVaultFloorY = 182

phantom.job = {
	phantomJr = 2003,
	phantom1 = 2400,
	phantom2 = 2410,
	phantom3 = 2411,
	phantom4 = 2412,
}
local lineJobs = { 2003, 2400, 2410, 2411, 2412 }

phantom.quest = {
	properIntroduction = 25000,
	-- Its record "1", set at the end of the Grand Pavilion scene, completes 25000
	introductionRecord = 25001,
	erstwhileVault = 25100,
	thatsSoRaven = 25101,
	erstwhileVaultRecord = 25102,
	thatsSoRavenRecord = 25103,
	poorAndRich = 25110,
	theLowdown = 25111,
	poorAndRichRecord = 25112,
	theLowdownRecord = 25113,
	whatsInAPhantom = 25120,
	expensiveAcquisition = 25121,
	empressAndThief = 25122,
	whatsInAPhantomRecord = 25123,
	empressAndThiefRecord = 25124,
}
-- QuestEx of A Proper Introduction (25000) holds the scenes and hints already shown
local onceQuest = 25000
local shown = "1"
-- The tutorial field a relog resumes at
local stageKey = "stage"

phantom.field = {
	forecastle = 915000000,
	waistDeck = 915000100,
	outside = 915000200,
	knightsChamber = 915000300,
	knightsChamberReturn = 915000301,
	ereve = 915000400,
	grandPavilion = 915000500,
	lumiere = 150000000,
	henesys = 100000000,
	smallPark = 200020001,
	orbisVaultEntrance = 915010000,
	orbisVault = 915010001,
	overlookedArea = 260010601,
	ariantVaultEntrance = 915010100,
	ariantVault = 915010101,
	lushForest = 240010102,
	leafreVaultEntrance = 915010200,
	leafreVault = 915010201,
}

-- Map.wz portal indexes the warps arrive at
phantom.portal = {
	-- 915000100 in00
	waistDeckIn = 1,
	-- 915000200 in00
	outsideIn = 2,
	-- 915000300 sp, the top floor of the chamber
	knightsChamberTop = 0,
	-- 150000000 sp at (17, -457)
	lumiereDeck = 2,
	-- out00 of 915010001, 915010101 and 915010201
	vaultOut = 1,
}

phantom.npc = {
	gastonAirship = 1402000,
	kidan = 1402001,
	cygnus = 1402100,
	neinheart = 1402101,
	mihile = 1402102,
	oz = 1402103,
	irena = 1402104,
	eckhart = 1402105,
	hawkeye = 1402106,
	kiriga = 1402200,
	kidis = 1402201,
	kiman = 1402202,
	kibelu = 1402203,
	hilla = 1402400,
	hillaGuard = 1402401,
	gaston = 1401000,
	renault = 1400003,
	smallCabinet = 1403000,
	treasureChest = 1403001,
	portrait = 1403003,
}

phantom.mob = {
	guardKnight = 9300498,
	guardKnightPost = 9300507,
	lock = 9001045,
	dustDwarf = 9001046,
	guardioso = 9001047,
}

phantom.item = {
	tutorialCarte = 1352104,
	carte = 1352100,
	cane = 1362001,
	powerElixir = 2000019,
}

phantom.medal = {
	heroNoMore = 1142375,
	withoutATrace = 1142376,
	mindOfTheRaven = 1142377,
	oneWhoRemembers = 1142378,
}

phantom.skill = {
	dexterousTraining = 20030206,
	toTheSkies = 20031203,
	shroudWalk = 20031205,
	skillSwipe = 20031207,
	loadout = 20031208,
	judgmentDraw = 20031209,
	judgmentDrawUpgrade = 20031210,
	ghostwalk = 20031211,
	chumpChange = 20031212,
	judgmentDrawAutoManual = 20031260,
}

-- The airship's two skills, on the keys the UI/tutorial phantom pages show (scan codes Delete and End)
phantom.tutorialKeys = {
	{ skill = phantom.skill.ghostwalk, key = 83 },
	{ skill = phantom.skill.chumpChange, key = 79 },
}

phantom.firstJobSkills = {
	phantom.skill.toTheSkies,
	phantom.skill.shroudWalk,
	phantom.skill.skillSwipe,
	phantom.skill.loadout,
	phantom.skill.dexterousTraining,
}
phantom.secondJobSkills = { phantom.skill.judgmentDraw, phantom.skill.judgmentDrawAutoManual }
phantom.fourthJobSkills = { phantom.skill.judgmentDrawUpgrade }

phantom.event = {
	tutorial = "phantom_tutorial",
	orbisVault = "phantom_vault2",
	ariantVault = "phantom_vault3",
	leafreVault = "phantom_vault4",
}

phantom.tutorialFields = {
	phantom.field.forecastle,
	phantom.field.waistDeck,
	phantom.field.outside,
	phantom.field.knightsChamber,
	phantom.field.knightsChamberReturn,
	phantom.field.ereve,
	phantom.field.grandPavilion,
}

phantom.video = {
	memory = "phantom_memory.avi",
	awakening = "phantom.avi",
}

-- Map/Effect.img/phantom and Sound/Field.img paths
phantom.effect = {
	airship = "phantom/mapname1",
	knightsChamber = "phantom/mapname2",
	grandPavilion = "phantom/mapname3",
	hilla = "phantom/hillah",
	skaia = "phantom/skaia",
	phantom = "phantom/phantom",
}
phantom.sound = {
	hilla = "Magatia/alceCircle",
	skaia = "phantom/skaia",
}
phantom.tutorialAvatarEffect = "Effect/OnUserEff.img/questEffect/phantom/tutorial"
phantom.tutorialImages = {
	"UI/tutorial/phantom/0/0",
	"UI/tutorial/phantom/1/0",
	"UI/tutorial/phantom/2/0",
	"UI/tutorial/phantom/3/0",
	"UI/tutorial/phantom/4/0",
}

-- The Knights' Chamber floors (Map.wz footholds at these y). 9300507 stands still
phantom.chamberGuards = {
	{ mob = phantom.mob.guardKnight, x = -2050, y = -1204 },
	{ mob = phantom.mob.guardKnightPost, x = -2420, y = -964 },
	{ mob = phantom.mob.guardKnight, x = -2070, y = -717 },
	{ mob = phantom.mob.guardKnightPost, x = -2070, y = -476 },
	{ mob = phantom.mob.guardKnight, x = -2430, y = -210 },
}

-- The Orbis vault's door (in00 at x 171) is what the Lock holds shut
phantom.lockX = 170
-- Three Dust Dwarves guard the Ariant vault door. No WZ life or script gives a count
phantom.dustDwarfX = { 0, 250, 450 }
phantom.guardiosoX = 0

function phantom.isPhantom(user: User): boolean
	return table.find(lineJobs, user.job) ~= nil
end

function phantom.isNewPhantom(user: User): boolean
	return user.job == phantom.job.phantomJr
end

function phantom.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == phantom.kStarted
end

function phantom.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == phantom.kCompleted
end

function phantom.isRecordDone(user: User, questId: number): boolean
	return user:quest(questId).record == phantom.recordDone
end

-- Writes an infoNumber record the line's complete demands read, once
function phantom.markRecord(user: User, questId: number): boolean
	if phantom.isRecordDone(user, questId) then
		return false
	end
	user:quest(questId):setRecord(phantom.recordDone)
	return true
end

-- The one mob of a quest's kill demand is down: its record counts it as "001"
function phantom.isKilled(user: User, questId: number): boolean
	return (tonumber(user:quest(questId).record) or 0) >= 1
end

function phantom.hasSeen(user: User, key: string): boolean
	return user:questEx(onceQuest, key) == shown
end

function phantom.markSeen(user: User, key: string)
	user:quest(onceQuest):setEx(key, shown)
end

-- True the first time a key is asked for, then never again for this character
function phantom.firstTime(user: User, key: string): boolean
	if phantom.hasSeen(user, key) then
		return false
	end
	phantom.markSeen(user, key)
	return true
end

-- A field script's private copy: moves the user into its own instance first
function phantom.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == phantom.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

function phantom.setStage(user: User, fieldId: number)
	if user:questEx(onceQuest, stageKey) ~= tostring(fieldId) then
		user:quest(onceQuest):setEx(stageKey, tostring(fieldId))
	end
end

-- The tutorial field a relog in the airship or Ereve goes back to
function phantom.stageField(user: User): number
	local stage = tonumber(user:questEx(onceQuest, stageKey))
	if stage ~= nil and table.find(phantom.tutorialFields, stage) ~= nil and stage ~= phantom.field.forecastle then
		return stage
	end
	return phantom.field.waistDeck
end

-- The tutorial's two skills: taught if missing, bound to their keys once
function phantom.bindTutorialKeys(user: User)
	for _, entry in phantom.tutorialKeys do
		if user:skillLevel(entry.skill) <= 0 then
			user:teachSkill(entry.skill, phantom.kBeginnerSkillLevel)
		end
	end
	if phantom.firstTime(user, "keys") then
		for _, entry in phantom.tutorialKeys do
			user:setFuncKeySkill(entry.skill, entry.key)
		end
	end
end

-- The tutorial's two skills and their keys go once the Phantom remembers the real ones
function phantom.forgetTutorialSkills(user: User)
	for _, entry in phantom.tutorialKeys do
		user:resetFuncKey(entry.skill)
		user:removeSkill(entry.skill)
	end
end

function phantom.teachSkills(user: User, skills: { number })
	for _, skill in skills do
		if user:skillLevel(skill) <= 0 then
			user:teachSkill(skill, phantom.kBeginnerSkillLevel)
		end
	end
end

-- Levels up one level at a time, with the AP and HP of each level
function phantom.growTo(user: User, level: number)
	while user.level < level do
		local need = user:expToLevel(user.level + 1)
		if need <= 0 or not user:gainExp(need, false) then
			return
		end
	end
end

-- Every point placed or free into LUK: STR, DEX and INT stay at 4
function phantom.allApToLuk(user: User)
	local free = user.ap
	if free > 0 and user:gainLuk(free) then
		user:gainAp(-free)
	end
	user:resetAp("luk")
end

-- The items plus the medal, unless the user already holds or wears that medal
function phantom.withMedal(user: User, items: { [number]: number }, medal: number): { [number]: number }
	local gifts = table.clone(items)
	if not user:hasItem(medal) and not user:isWearing(medal) then
		gifts[medal] = 1
	end
	return gifts
end

export type Line = direction.Line

function phantom.me(text: string): Line
	return { text = text, player = true }
end

function phantom.by(speaker: number, text: string): Line
	return { text = text, speaker = speaker }
end

-- A talking scene the player cannot walk out of. The LP 599 lock would close its dialogs
function phantom.scene(user: User, lines: { Line })
	direction.begin(user, { lock = false })
	direction.talk(user, lines)
	direction.finish(user)
end

-- A scene once per key and character
function phantom.sceneOnce(user: User, key: string, lines: { Line })
	if phantom.firstTime(user, key) then
		phantom.scene(user, lines)
	end
end

local function speakerOf(npc: Npc, line: Line): Npc
	local speaker = line.speaker
	if speaker ~= nil then
		return npc:speaker(speaker)
	end
	return npc
end

-- Every line as Next. An ask or a closing line follows
function phantom.talk(npc: Npc, lines: { Line })
	for _, line in lines do
		speakerOf(npc, line):sayNext(line.text, { playerSpeaks = line.player })
	end
end

function phantom.close(npc: Npc, line: Line)
	speakerOf(npc, line):sayOk(line.text, { playerSpeaks = line.player })
end

local makeRoom = phantom.me("#b(I should make room in my Equip inventory before I go rummaging through my old things.)#k")
local notYet = phantom.me("#b(Not yet. There's still something I need to take care of first.)#k")

export type Advance = {
	quest: number,
	-- The infoNumber record the quest's complete demand reads
	record: number,
	fromJob: number,
	toJob: number,
	medal: number,
	skills: { number }?,
	lines: { Line },
	closing: Line?,
}

-- The record, the quest completed, then the job, the medal and the skills
function phantom.advance(npc: Npc, user: User, step: Advance): boolean
	local quest = user:quest(step.quest)
	if user.job ~= step.fromJob or quest.state ~= phantom.kStarted then
		return false
	end
	local gifts = phantom.withMedal(user, {}, step.medal)
	if not user:canExchange(gifts) then
		phantom.close(npc, makeRoom)
		return false
	end
	phantom.talk(npc, step.lines)
	phantom.markRecord(user, step.record)
	if not quest:complete() then
		phantom.close(npc, notYet)
		return false
	end
	if not user:setJob(step.toJob) then
		log(`[Phantom] character {user.id} could not become job {step.toJob}`)
		return false
	end
	if next(gifts) ~= nil then
		user:exchange(gifts)
	end
	local skills = step.skills
	if skills ~= nil then
		phantom.teachSkills(user, skills)
	end
	local closing = step.closing
	if closing ~= nil then
		phantom.close(npc, closing)
	end
	return true
end

-- Where Lumiere sets a passenger down
local destinations = {
	100000000,
	101000000,
	102000000,
	103000000,
	104000000,
	120000000,
	130000000,
	140000000,
	200000000,
	211000000,
	220000000,
	240000000,
	250000000,
	260000000,
	261000000,
	310000000,
}

-- The pilot's menu of towns below the airship. End Chat keeps the user aboard
function phantom.departure(npc: Npc, user: User)
	local names: { string } = {}
	for _, destination in destinations do
		table.insert(names, `#m{destination}#`)
	end
	local choice = npc:askMenu("Lumiere can set you down over any town in Maple World. Where to?", names)
	local destination = destinations[choice + 1]
	if destination == nil then
		return
	end
	user:warp(destination)
end

return phantom
