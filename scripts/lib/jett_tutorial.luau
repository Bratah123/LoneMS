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
-- Map.wz Effect.img newPirate pendant_w for a female Jett, pendant_m for a male one
tutorial.kFemale = 1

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
	hoodedBurke = 9270084,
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
	-- The core as Jett describes it to Black Bark, shown with #i in the dialog
	core = 1352303,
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
tutorial.escapeKey = "escape"
tutorial.wreckKey = "wreck"
tutorial.blackBarkKey = "blackBark"

local directionPath = "Effect/DirectionNewPirate.img/"
local screenPath = "Map/Effect.img/newPirate/"

-- An Effect.wz DirectionNewPirate image (effect/tuto/pirateAttack, newPirate/attack_tuto, ...)
function tutorial.effect(name: string): string
	return directionPath .. name
end

-- A Map.wz Effect.img newPirate screen image (text0, Shuttle/0, pendant_w, wakeup2, ...)
function tutorial.screen(user: User, name: string)
	user:screenEffect(screenPath .. name)
end

-- Map.wz Effect.img newPirate frame delays, in ms
tutorial.screenMs = {
	text0 = 9800,
	text1 = 2300,
	shuttle = 4100,
	timeTravel = 3500,
	pendant = 4000,
	wakeup2 = 7600,
}

-- Effect.wz DirectionNewPirate newPirate balloonMsg1 / balloonMsg2 images by their text
tutorial.balloonImage = {
	exclaim = "balloonMsg1/1",
	outOfTheWay = "balloonMsg1/3",
	escapeAllILeft = "balloonMsg1/7",
	feelSoWeak = "balloonMsg1/9",
	thatsStrange = "balloonMsg1/10",
	theAirship = "balloonMsg1/11",
	theCore = "balloonMsg1/12",
	theCoreIsGone = "balloonMsg1/13",
	fallenNearHere = "balloonMsg1/14",
	redHead = "balloonMsg1/15",
	thisWay = "balloonMsg1/16",
	burkeAsk = "balloonMsg1/17",
	burkeShout = "balloonMsg1/18",
	howCouldYou = "balloonMsg1/19",
	findTheKey = "balloonMsg1/20",
	silence = "balloonMsg1/21",
	comeHereQuickly = "balloonMsg2/0",
	hurry = "balloonMsg2/1",
	getOnTheAirship = "balloonMsg2/2",
	giveBackTheCore = "balloonMsg2/3",
	hehHehHeh = "balloonMsg2/4",
	aFriend = "balloonMsg2/5",
	areTheyDead = "balloonMsg2/6",
	barelySurvived = "balloonMsg2/7",
	notOneOfUs = "balloonMsg2/8",
	npcExclaim = "balloonMsg2/9",
	npcSilence = "balloonMsg2/11",
	grr = "balloonMsg2/21",
}

-- The frame delay of every newPirate balloon the tutorial shows
local balloonMs = 2000

-- A balloon over the avatar for its frame delay, offset from the head by x and y
function tutorial.balloon(user: User, image: string, x: number?, y: number?)
	direction.balloon(user, tutorial.effect(`newPirate/{image}`), balloonMs, x, y)
	user:delay(balloonMs)
end

-- The same over a field NPC, skipped when that NPC is not here
function tutorial.npcBalloon(user: User, npcObjectId: number, image: string)
	if npcObjectId == 0 then
		return
	end
	direction.npcBalloon(user, npcObjectId, tutorial.effect(`newPirate/{image}`), balloonMs)
	user:delay(balloonMs)
end

-- A balloon over a field NPC and one over the avatar at the same time
function tutorial.bothBalloons(user: User, npcObjectId: number, npcImage: string, myImage: string)
	if npcObjectId ~= 0 then
		direction.npcBalloon(user, npcObjectId, tutorial.effect(`newPirate/{npcImage}`), balloonMs)
	end
	tutorial.balloon(user, myImage)
end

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

-- The object id of the NPC, spawned at x, y for this user when it is not here yet
function tutorial.placeNpc(field: Field, templateId: number, x: number, y: number, flip: boolean): number
	local objectId = field:findNpc(templateId)
	if objectId == 0 then
		objectId = field:spawnNpc(templateId, x, y, { flip = flip })
	end
	return objectId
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

-- The guards come from the right of node 1 (-166), on the floor at y -120
local guardXs = { 0, 60, 120 }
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
tutorial.keyKeeperLine = "The #bKey Keeper#k should have it. Hurry and get the #rMaster Key#k before the guards come!"

tutorial.stretchYourLegsLine = "Why don't you get out and stretch your legs. If you're gonna stay a while, you should start getting in good with the crew right away. They're a lively bunch at the best of times. Come by the #bNavigation Room#k when you're done."

-- Defeat the Guards! (53245) ends at Burke, from his click, q53245e or the out00 door
function tutorial.finishGuards(speaker: Npc, user: User): boolean
	if tutorial.isCompleted(user, tutorial.quest.defeatTheGuards) then
		return true
	end
	if not tutorial.completeWhenDone(user, tutorial.quest.defeatTheGuards) then
		if user.instanceId ~= tutorial.kSharedInstance then
			tutorial.spawnGuards(user, user.field)
		end
		speaker:sayOk(tutorial.guardsLeftLine, { playerSpeaks = true })
		return false
	end
	local me = { playerSpeaks = true }
	speaker:sayNext("The ship should be beyond the portal. That's our ticket out of here... if we can get in.")
	speaker:sayNext("The lockdown protocols are going to be impossible to get by without the #rMaster Key#k...")
	speaker:sayNext("Master Key?!", me)
	speaker:sayOk(tutorial.keyKeeperLine)
	user:progressMessage("Follow the arrows to the Key Keeper's Room.")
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
	container:sayNext("(This oughtta get us off of this rock...)")
	container:sayOk("(I've got the Master Key. What am I waiting for?! I should get back to #bBurke#k.)", { playerSpeaks = true })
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
