--!strict
-- The Jett creation tutorial: Space Station Hectare to the Nautilus Bunkroom (Quest.wz 53245-53247, 53257)
local direction = require("lib/direction")

local tutorial = {}

tutorial.kNotStarted = 0
tutorial.kStarted = 1
tutorial.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
tutorial.kSharedInstance = 0
-- Quest.wz 53245-53247 job demand: a new Jett is created as 508 with sub job 10
tutorial.kJettJob = 508
tutorial.kJettSubJob = 10
-- Quest.wz 53256 lvmin: the tutorial mobs and quests give no EXP, so the bunkroom raises the rest
tutorial.kHandOffLevel = 10

tutorial.quest = {
	defeatTheGuards = 53245,
	coveringTheScreen = 53246,
	findTheMasterKey = 53247,
	kyrinOfTheNautilus = 53256,
	nautilusRecord = 53257,
}
-- Quest.wz 53256 start demand: infoNumber 53257 infoex value
tutorial.nautilusRecordDone = "1"

tutorial.field = {
	sceneChange1 = 552000060,
	hectare1 = 552000010,
	keyKeepersRoom = 552000021,
	hectare2Entrance = 552000022,
	hectare2 = 552000020,
	sceneChange2 = 552000061,
	wreckedAirship1 = 552000030,
	wreckedAirship2 = 552000040,
	sceneChange3 = 552000062,
	nautilusBunkroom = 552000050,
	navigationRoom = 120000101,
}

tutorial.mob = {
	guard = 9420564,
	keyKeeper = 9420567,
}

tutorial.npc = {
	burke = 9270083,
	masterKeyContainer = 9270085,
	blackBark = 9270086,
	burntRemains = 9270087,
	brokenWoodenBox = 9270082,
	bunkroomBlackBark = 9270088,
	bunkroomKyrin = 9270089,
}

tutorial.item = {
	-- Character.wz reqLevel 10 Fist, the only secondary a v162 Jett can wear
	basicFist = 1352820,
}

-- The solo events of the two fields that spawn mobs, returning where Map.wz returnMap does
tutorial.event = {
	hectare1 = "jett_hectare",
	keyKeepersRoom = "jett_key_keeper",
}

-- Skill.wz 508.img Tutorial Skills, each at its common/maxLevel
tutorial.tutorialSkills = {
	{ skill = 5081010, level = 30 },
	{ skill = 5081011, level = 5 },
	{ skill = 5081012, level = 10 },
}

-- Map.wz user/stat of 552000010, 552000020, 552000021 and 552000022, sent as LP 47
tutorial.forcedStats = {
	str = 999,
	dex = 999,
	int = 999,
	luk = 999,
	pad = 255,
	mad = 0,
	acc = 999,
	eva = 999,
	speed = 80,
	jump = 140,
}

-- QuestEx of Defeat the Guards! (53245) holds the tutorial's one-time steps
local onceQuest = 53245
local done = "1"
tutorial.wreckKey = "wreck"
tutorial.blackBarkKey = "blackBark"

local directionPath = "Effect/DirectionNewPirate.img/"
local screenPath = "Map/Effect.img/newPirate/"

-- An Effect.wz DirectionNewPirate image (effect/tuto/pirateAttack, newPirate/balloonMsg1/0, ...)
function tutorial.effect(name: string): string
	return directionPath .. name
end

-- A Map.wz Effect.img newPirate screen image (text0, Shuttle/0, whiteOut, pendant_w, ...)
function tutorial.screen(user: User, name: string)
	user:screenEffect(screenPath .. name)
end

-- Map.wz Effect.img newPirate frame delays, in ms
tutorial.screenMs = {
	text0 = 9800,
	shuttle = 4100,
	timeTravel = 3500,
	whiteOut = 5000,
	pendant = 4000,
	text6 = 2800,
}

function tutorial.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == tutorial.kStarted
end

function tutorial.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == tutorial.kCompleted
end

function tutorial.isHandedOff(user: User): boolean
	return user:quest(tutorial.quest.nautilusRecord).record == tutorial.nautilusRecordDone
end

-- A new Jett still inside the prelude, the only character the tutorial fields play for
function tutorial.isTutorialJett(user: User): boolean
	return user.job == tutorial.kJettJob and user.subJob == tutorial.kJettSubJob and not tutorial.isHandedOff(user)
end

function tutorial.hasDone(user: User, key: string): boolean
	return user:questEx(onceQuest, key) == done
end

function tutorial.markDone(user: User, key: string)
	user:quest(onceQuest):setEx(key, done)
end

-- The tutorial quests are QuestInfo blocked, so the client never starts them and the scripts force them
function tutorial.ensureStarted(user: User, questId: number)
	if user:questState(questId) == tutorial.kNotStarted then
		user:quest(questId):forceStart()
	end
end

-- Completes a started quest once its demand holds. True once it is complete
function tutorial.completeWhenDone(user: User, questId: number): boolean
	local quest = user:quest(questId)
	if quest.state == tutorial.kStarted and quest:canComplete() then
		quest:complete()
	end
	return quest.state == tutorial.kCompleted
end

-- A field script's private copy: moves the user into its own instance first
function tutorial.enterSolo(user: User, fieldId: number, event: string)
	if user.instanceId == tutorial.kSharedInstance then
		user:createInstance(event, fieldId)
	end
end

function tutorial.applyForcedStats(user: User)
	user:setForcedStat(tutorial.forcedStats)
end

function tutorial.teachTutorialSkills(user: User)
	for _, entry in tutorial.tutorialSkills do
		if user:skillLevel(entry.skill) == 0 then
			user:teachSkill(entry.skill, entry.level)
		end
	end
end

-- The tutorial skills go once the Jett wakes on the Nautilus
function tutorial.forgetTutorialSkills(user: User)
	for _, entry in tutorial.tutorialSkills do
		if user:skillLevel(entry.skill) > 0 then
			user:resetFuncKey(entry.skill)
			user:removeSkill(entry.skill)
		end
	end
end

-- Levels up one level at a time, with the AP, SP and HP of each level
function tutorial.growTo(user: User, level: number)
	while user.level < level do
		local need = user:expToLevel(user.level + 1)
		if need <= 0 or not user:gainExp(need, false) then
			return
		end
	end
end

-- A walking scene with dialogs: LP 600 only, so the dialog windows stay open
function tutorial.beginWalk(user: User)
	direction.begin(user, { lock = false })
end

-- A still scene with no dialog: the UI and keys locked as well
function tutorial.beginStill(user: User)
	direction.begin(user)
end

-- Ends the scene and moves on: every warp of a scene goes after direction.finish
function tutorial.moveOn(user: User, fieldId: number)
	direction.finish(user)
	user:warp(fieldId)
end

-- A run of balloon images over the avatar, each for its own frame delay
function tutorial.balloons(user: User, folder: string, delays: { number })
	for index, ms in delays do
		direction.balloon(user, tutorial.effect(`newPirate/{folder}/{index - 1}`), ms)
		user:delay(ms)
	end
end

-- Effect.wz DirectionNewPirate newPirate/balloonMsg1 0-21 and balloonMsg2 0-25 frame delays
tutorial.balloonMsg1Delays = table.create(22, 2000)
tutorial.balloonMsg1Delays[9] = 3000
tutorial.balloonMsg2Delays = table.create(26, 2000)

export type Line = direction.Line

function tutorial.me(text: string): Line
	return { text = text, player = true }
end

function tutorial.by(speaker: number, text: string): Line
	return { text = text, speaker = speaker }
end

function tutorial.talk(user: User, lines: { Line })
	direction.talk(user, lines)
end

-- The guards stand between node 1 (-166) and the out00 door (-444), on the floor at y -120
local guardXs = { -230, -280, -330 }
local floorY = -120
-- The Key Keeper stands between node 0 (171) and the Master Key Container (-376)
local keyKeeperX = -150

-- The three guards of 53245 in the user's copy of 552000010, while their kills are still owed
function tutorial.spawnGuards(user: User, field: Field)
	local quest = user:quest(tutorial.quest.defeatTheGuards)
	if field:mobCount(tutorial.mob.guard) > 0 or quest.state ~= tutorial.kStarted or quest:canComplete() then
		return
	end
	for _, x in guardXs do
		field:spawnMobs(tutorial.mob.guard, x, floorY)
	end
end

-- The Key Keeper of 53247 in the user's copy of 552000021, while its kill is still owed
function tutorial.spawnKeyKeeper(user: User, field: Field)
	local quest = user:quest(tutorial.quest.findTheMasterKey)
	if field:mobCount(tutorial.mob.keyKeeper) > 0 or quest.state ~= tutorial.kStarted or quest:canComplete() then
		return
	end
	field:spawnMobs(tutorial.mob.keyKeeper, keyKeeperX, floorY)
end

-- Quest.wz Say.img 53245 1/stop/mob
tutorial.guardsLeftLine = "Those varmints! I need to finish them off and get out of here!"

-- Defeat the Guards! (53245) ends: at Burke, from q53245e or the door of 552000010
function tutorial.finishGuards(speaker: Npc, user: User): boolean
	if not tutorial.completeWhenDone(user, tutorial.quest.defeatTheGuards) then
		if user.instanceId ~= tutorial.kSharedInstance then
			tutorial.spawnGuards(user, user.field)
		end
		speaker:sayOk(tutorial.guardsLeftLine, { playerSpeaks = true })
		return false
	end
	speaker:sayNext("Nice shooting, partner. The vault with the core only opens with the ship's Master Key, and the Key Keeper never lets it out of its sight.")
	speaker:sayOk("Its room is right through this door. Take it down and get that key.")
	return true
end

-- Find the Master Key! (53247) ends at the Master Key Container, from its click or q53247e
function tutorial.openMasterKey(container: Npc, user: User): boolean
	if not tutorial.completeWhenDone(user, tutorial.quest.findTheMasterKey) then
		if user.instanceId ~= tutorial.kSharedInstance then
			tutorial.spawnKeyKeeper(user, user.field)
		end
		container:sayOk("I have to find the Master Key for the ship!!", { playerSpeaks = true })
		return false
	end
	container:sayOk("This is the Master Key for the ship.", { playerSpeaks = true })
	return true
end

-- Gives the Basic Fist, worn when the secondary slot is empty
function tutorial.giveBasicFist(user: User): boolean
	local fist = tutorial.item.basicFist
	if user:isWearing(fist) or user:hasItem(fist) then
		return true
	end
	if user:wornItemFor(fist) == 0 and user:wearNewEquip(fist) then
		return true
	end
	return user:exchange({ [fist] = 1 })
end

-- The Nautilus Bunkroom: level 10, the Basic Fist, and QR 53257 so 53256 starts at Kyrin
function tutorial.handOff(user: User): boolean
	tutorial.forgetTutorialSkills(user)
	tutorial.growTo(user, tutorial.kHandOffLevel)
	if not tutorial.giveBasicFist(user) then
		user:message("Make room in your Equip inventory, then enter the Nautilus Bunkroom again.", "notice")
		return false
	end
	for _, questId in { tutorial.quest.defeatTheGuards, tutorial.quest.coveringTheScreen, tutorial.quest.findTheMasterKey } do
		if tutorial.isStarted(user, questId) then
			user:quest(questId):forceComplete()
		end
	end
	user:quest(tutorial.quest.nautilusRecord):setRecord(tutorial.nautilusRecordDone)
	return true
end

return tutorial
