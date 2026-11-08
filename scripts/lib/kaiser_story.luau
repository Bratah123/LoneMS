--!strict
-- The Kaiser tutorial scenes and waves: the last battle, then Decades Later
local direction = require("lib/direction")
local kaiser = require("lib/kaiser")

local story = {}

export type Line = direction.Line

export type Spawn = {
	mob: number,
	x: number,
	count: number?,
}

-- A tutorial field's fight: its waves in order, then the next field
export type Battle = {
	y: number,
	waves: { { Spawn } },
	next: number,
	message: string,
}

story.event = "kaiser_tutorial"

-- QuestEx 25701 (no Quest.wz entry): the checkpoint and the scenes shown
local recordQuest = 25701
local checkpointKey = "field"
local shown = "1"

-- Mob.wz level 1, exp 0 specters (fixedDamage 999999) and priests
story.mob = {
	specterShieldbearer = 9300545,
	guerrillaSpecter = 9300546,
	warriorSpecter = 9300547,
	magicianSpecter = 9300548,
	reaperSpecter = 9300549,
	nefariousPriest = 9300560,
	nefariousPriest2 = 9300561,
	nefariousPriest3 = 9300562,
}

story.npc = {
	magnus = 3000131,
}

-- The instance's fields: the past, then Decades Later
story.pastFields = {
	kaiser.field.greatTempleInterior,
	kaiser.field.eastPantheon,
	kaiser.field.eastPantheon2,
	kaiser.field.heliseumOutskirts,
	kaiser.field.heliseumOutskirts2,
	kaiser.field.heliseumOutskirts3,
	kaiser.field.magnusVideo,
	kaiser.field.heliseum,
	kaiser.field.powerOfMagnus,
	kaiser.field.magnusAmbush,
	kaiser.field.kaisersAwakening,
}

story.presentFields = {
	kaiser.field.decadesLater,
	kaiser.field.nearEastSanctum,
	kaiser.field.eastSanctum,
	kaiser.field.sanctum3,
	kaiser.field.sanctum4,
	kaiser.field.pantheonClinic,
}

story.fields = table.clone(story.pastFields)
for _, fieldId in story.presentFields do
	table.insert(story.fields, fieldId)
end

export type ForcedStats = {
	str: number?,
	dex: number?,
	int: number?,
	luk: number?,
	pad: number?,
	pdd: number?,
	mad: number?,
	mdd: number?,
	acc: number?,
	eva: number?,
	speed: number?,
	jump: number?,
	speedMax: number?,
}

-- Map.wz user/stat of the past fields and of Decades Later, sent as LP 47
local forcedStats: ForcedStats = {
	str = 999,
	dex = 999,
	int = 999,
	luk = 999,
	pad = 255,
	mad = 0,
	jump = 140,
	speed = 100,
	acc = 999,
	eva = 999,
}
story.forcedStats = forcedStats

local forcedStatFields = {
	kaiser.field.greatTempleInterior,
	kaiser.field.eastPantheon,
	kaiser.field.eastPantheon2,
	kaiser.field.heliseumOutskirts,
	kaiser.field.heliseumOutskirts2,
	kaiser.field.heliseumOutskirts3,
	kaiser.field.magnusVideo,
	kaiser.field.heliseum,
	kaiser.field.decadesLater,
}

function story.hasForcedStats(fieldId: number): boolean
	return table.find(forcedStatFields, fieldId) ~= nil
end

local specterLine = "Defeat the Specters."

story.battles = {
	[kaiser.field.eastPantheon] = {
		y = -50,
		next = kaiser.field.eastPantheon2,
		message = specterLine,
		waves = {
			{
				{ mob = story.mob.specterShieldbearer, x = -2100 },
				{ mob = story.mob.guerrillaSpecter, x = -1600, count = 2 },
			},
			{
				{ mob = story.mob.warriorSpecter, x = -1500, count = 2 },
				{ mob = story.mob.guerrillaSpecter, x = -2100 },
			},
		},
	},
	[kaiser.field.eastPantheon2] = {
		y = -50,
		next = kaiser.field.heliseumOutskirts,
		message = specterLine,
		waves = {
			{
				{ mob = story.mob.warriorSpecter, x = -2100, count = 2 },
				{ mob = story.mob.magicianSpecter, x = -1300, count = 2 },
			},
			{
				{ mob = story.mob.specterShieldbearer, x = -2000 },
				{ mob = story.mob.reaperSpecter, x = -1400, count = 2 },
			},
		},
	},
	[kaiser.field.heliseumOutskirts2] = {
		y = 100,
		next = kaiser.field.heliseumOutskirts3,
		message = "Break through the Specters' trap.",
		waves = {
			{
				{ mob = story.mob.magicianSpecter, x = -1300, count = 2 },
				{ mob = story.mob.reaperSpecter, x = -500, count = 2 },
			},
			{
				{ mob = story.mob.specterShieldbearer, x = -1400 },
				{ mob = story.mob.guerrillaSpecter, x = -1100 },
				{ mob = story.mob.warriorSpecter, x = -700 },
				{ mob = story.mob.magicianSpecter, x = -400 },
				{ mob = story.mob.reaperSpecter, x = -1000 },
			},
		},
	},
	[kaiser.field.eastSanctum] = {
		y = 200,
		next = kaiser.field.sanctum3,
		message = "Drive the intruders out of the East Sanctum.",
		waves = {
			{
				{ mob = story.mob.nefariousPriest, x = 0, count = 2 },
				{ mob = story.mob.nefariousPriest2, x = 300 },
			},
			{
				{ mob = story.mob.nefariousPriest2, x = -100 },
				{ mob = story.mob.nefariousPriest3, x = 250, count = 2 },
			},
		},
	},
} :: { [number]: Battle }

-- Map.wz copies of East Pantheon and of the trapped Heliseum Outskirts
local copyRanges = {
	{ first = 940001011, last = 940001029, base = kaiser.field.eastPantheon },
	{ first = 940001111, last = 940001129, base = kaiser.field.heliseumOutskirts2 },
}

local function baseField(fieldId: number): number
	for _, range in copyRanges do
		if fieldId >= range.first and fieldId <= range.last then
			return range.base
		end
	end
	return fieldId
end

local function isPresent(fieldId: number): boolean
	return table.find(story.presentFields, fieldId) ~= nil
end

-- A Kaiser Jr, or a 1st job Kaiser who has not been sent to Fenelle yet
function story.isTutorialKaiser(user: User): boolean
	if user.job == kaiser.job.beginner then
		return true
	end
	return user.job == kaiser.job.kaiser1 and user:questState(kaiser.quest.awakening) == kaiser.kNotStarted
end

-- The field the tutorial reached last, or nil
function story.checkpoint(user: User): number?
	local saved = tonumber(user:questEx(recordQuest, checkpointKey))
	if saved == nil or table.find(story.fields, saved) == nil then
		return nil
	end
	return saved
end

-- A new instance starts at the checkpoint, in the half that fits the job
function story.entryField(user: User, fieldId: number): number
	local entry = baseField(fieldId)
	local saved = story.checkpoint(user)
	if entry == kaiser.field.greatTempleInterior and saved ~= nil then
		entry = saved
	end
	if table.find(story.fields, entry) == nil then
		entry = kaiser.field.greatTempleInterior
	end
	if isPresent(entry) ~= (user.job ~= kaiser.job.beginner) then
		return kaiser.field.decadesLater
	end
	return entry
end

-- A done Kaiser leaves, a new one goes into its own copy
function story.enter(user: User, field: Field)
	if not story.isTutorialKaiser(user) then
		user:warp(kaiser.field.pantheonTemple)
	end
	kaiser.enterSolo(user, story.entryField(user, field.id), story.event)
	local here = tostring(field.id)
	if user:questEx(recordQuest, checkpointKey) ~= here then
		user:quest(recordQuest):setEx(checkpointKey, here)
	end
end

-- True the first time a scene is asked for, then never again for this character
function story.firstTime(user: User, key: string): boolean
	if user:questEx(recordQuest, key) == shown then
		return false
	end
	user:quest(recordQuest):setEx(key, shown)
	return true
end

-- A scene with dialogs: LP 600 only, so dialogs stay open and walks work
function story.begin(user: User)
	direction.begin(user, { lock = false })
end

-- A still scene with no dialog: the UI and keys locked as well
function story.beginStill(user: User)
	direction.begin(user)
end

function story.talk(user: User, lines: { Line })
	direction.talk(user, lines)
end

-- The player's own lines, one page each
function story.think(user: User, lines: { string })
	local talk: { Line } = {}
	for _, text in lines do
		table.insert(talk, { player = true, text = text })
	end
	direction.talk(user, talk)
end

-- Every warp of a scene goes after direction.finish
function story.moveOn(user: User, fieldId: number)
	direction.finish(user)
	user:warp(fieldId)
end

-- Stops the walk at a direction node
function story.stop(user: User)
	user:forcedInput("none")
end

-- Gigas Wave 60001229, the former Kaiser's skill for the battle
function story.teachGigasWave(user: User)
	if user:skillLevel(kaiser.skill.tutorialGigasWave) == 0 then
		user:teachSkill(kaiser.skill.tutorialGigasWave, 1)
	end
end

function story.forgetGigasWave(user: User)
	if user:skillLevel(kaiser.skill.tutorialGigasWave) > 0 then
		user:removeSkill(kaiser.skill.tutorialGigasWave)
	end
end

local function spawnInField(field: Field, battle: Battle, wave: { Spawn })
	for _, spawn in wave do
		field:spawnMobs(spawn.mob, spawn.x, battle.y, spawn.count or 1)
	end
end

-- The scene is over: the Kaiser is free and the field's first wave appears once
function story.startBattle(user: User, field: Field)
	local battle = story.battles[field.id]
	direction.finish(user)
	if battle == nil then
		return
	end
	if field:mobCount() == 0 then
		spawnInField(field, battle, battle.waves[1])
	end
	if field:mobCount() == 0 then
		user:warp(battle.next)
	end
	user:progressMessage(battle.message)
end

-- Seconds between the last kill of a battle and the move to the next field
local clearedSeconds = 2

-- A battle field's state.phase: fighting (wave), clearing, then cleared
export type BattlePhase = "fighting" | "clearing" | "cleared"

export type BattleProgress = {
	phase: BattlePhase,
	wave: number,
}

local function findProgress(instance: Instance, fieldId: number): BattleProgress?
	local battles: { [number]: BattleProgress }? = instance.state.battles
	return if battles ~= nil then battles[fieldId] else nil
end

-- The field script spawns wave 1, so a battle never seen is fighting it
local function progressOf(instance: Instance, fieldId: number): BattleProgress
	local battles: { [number]: BattleProgress } = instance.state.battles or {}
	instance.state.battles = battles
	local progress = battles[fieldId]
	if progress == nil then
		progress = { phase = "fighting", wave = 1 }
		battles[fieldId] = progress
	end
	return progress
end

local function clearedTimer(fieldId: number): string
	return `cleared{fieldId}`
end

-- The next wave once a wave is down, then the timer to the next field
function story.onBattleMobDie(instance: Instance, fieldId: number)
	local battle = story.battles[fieldId]
	if battle == nil or instance:mobCount(fieldId) > 0 then
		return
	end
	local progress = progressOf(instance, fieldId)
	if progress.phase == "clearing" then
		return
	end
	-- A cleared field fought again starts over from its field script's wave 1
	if progress.phase == "cleared" then
		progress.phase = "fighting"
		progress.wave = 1
	end
	local wave = battle.waves[progress.wave + 1]
	if wave ~= nil then
		progress.wave += 1
		for _, spawn in wave do
			instance:spawnMobs(fieldId, spawn.mob, spawn.x, battle.y, spawn.count or 1)
		end
		return
	end
	progress.phase = "clearing"
	instance:setTimer(clearedTimer(fieldId), clearedSeconds)
end

-- The instance's onEnter: a return while clearing loses its respawned wave 1
function story.onBattleEnter(instance: Instance, fieldId: number)
	local progress = findProgress(instance, fieldId)
	if progress ~= nil and progress.phase == "clearing" then
		instance:removeMobs(fieldId)
	end
end

-- The instance's onTimer: the cleared battle's next field
function story.onBattleTimer(instance: Instance, name: string)
	local fieldId = tonumber(string.match(name, "^cleared(%d+)$"))
	if fieldId == nil then
		return
	end
	local battle = story.battles[fieldId]
	local progress = findProgress(instance, fieldId)
	if battle == nil or progress == nil or progress.phase ~= "clearing" then
		return
	end
	progress.phase = "cleared"
	for _, characterId in instance:members() do
		instance:warp(characterId, battle.next)
	end
end

-- kaiser.avi, 2602 frames at 41666 us (108 s)
story.video = "kaiser.avi"

local illustrationMs = 7200

-- Effect.wz Direction9 reserved scenes, each one 7200 ms illustration
story.illustrations = {
	[kaiser.field.powerOfMagnus] = {
		scene = "Effect/Direction9.img/KaiserTutorial/Scene0",
		next = kaiser.field.magnusAmbush,
	},
	[kaiser.field.magnusAmbush] = {
		scene = "Effect/Direction9.img/KaiserTutorial/Scene1",
		next = kaiser.field.kaisersAwakening,
	},
	[kaiser.field.kaisersAwakening] = {
		scene = "Effect/Direction9.img/KaiserStory/Scene0",
		next = kaiser.field.decadesLater,
	},
}

-- An illustration field (isHideUI): the picture, then the next field
function story.showIllustration(user: User, field: Field)
	story.enter(user, field)
	local illustration = story.illustrations[field.id]
	if illustration == nil then
		return
	end
	story.beginStill(user)
	user:showReservedEffect(illustration.scene)
	user:delay(illustrationMs)
	story.moveOn(user, illustration.next)
end

-- Direction9 effect/tuto/Effect: 15 frames of the Kaiser's transformation
story.awakeningEffect = "Effect/Direction9.img/effect/tuto/Effect/0"
story.awakeningEffectMs = 1500

-- Map.wz Effect.img kaiser/text0, the screen text of Decades Later
story.decadesLaterText = "kaiser/text0"

-- Levels up one level at a time to 10, with the AP and HP of each level
function story.growToFirstJob(user: User)
	while user.level < 10 do
		local need = user:expToLevel(user.level + 1)
		if need <= 0 or not user:gainExp(need, false) then
			return
		end
	end
end

local rebornKey = "reborn"

-- Nova's Essence and Kaiser Reborn, once, when the Equip inventory has room
function story.giveRebornGifts(user: User)
	if user:questEx(recordQuest, rebornKey) == shown then
		return
	end
	local gifts = { [kaiser.shield.essence] = 1, [kaiser.medal.reborn] = 1 }
	if not user:canExchange(gifts) then
		user:message("Make room in your Equip inventory to receive Nova's Essence and your medal.")
		return
	end
	if user:exchange({ [kaiser.medal.reborn] = 1 }) then
		user:quest(recordQuest):setEx(rebornKey, shown)
		kaiser.wearDragonSoul(user, kaiser.shield.essence)
	end
end

-- Decades Later: the new Kaiser at level 10, job 6100 and the gifts
function story.awaken(user: User)
	story.forgetGigasWave(user)
	if user.job == kaiser.job.beginner then
		story.growToFirstJob(user)
		if not user:setJob(kaiser.job.kaiser1) then
			log(`[Kaiser] character {user.id} could not become job {kaiser.job.kaiser1}`)
		end
	end
	story.giveRebornGifts(user)
end

-- The end: Kaiser Awakening (25720) started and the way to Fenelle
function story.finishTutorial(user: User)
	story.forgetGigasWave(user)
	story.giveRebornGifts(user)
	local awakening = user:quest(kaiser.quest.awakening)
	if awakening.state == kaiser.kNotStarted then
		awakening:forceStart()
	end
	story.moveOn(user, kaiser.field.pantheonTemple)
end

-- The first NPC of that template here, spawned once
function story.spawnNpc(field: Field, templateId: number, x: number, y: number, flip: boolean?): number
	local objectId = field:findNpc(templateId)
	if objectId == 0 then
		objectId = field:spawnNpc(templateId, x, y, { flip = flip })
	end
	return objectId
end

return story
