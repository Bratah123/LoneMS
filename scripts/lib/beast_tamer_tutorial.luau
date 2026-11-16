--!strict
-- The Beast Tamer tutorial in Arboren: 866100000-866138000, quests 59000-59020
local beastTamer = require("lib/beast_tamer")
local direction = require("lib/direction")
local skip = require("lib/beast_tamer_tutorial_skip")

local tutorial = {}

local kStarted = beastTamer.kStarted
local kCompleted = beastTamer.kCompleted

local field = {
	intro = 866100000,
	village = 866101000,
	outskirts = 866102000,
	trapWoods = 866103000,
	catScene = 866104000,
	bellWoods = 866105000,
	wolfScene = 866106000,
	wolfWoods = 866107000,
	outskirtsBack = 866108000,
	returnScene = 866109000,
	laiTown = 866110000,
	invasionScene = 866111000,
	powahTown = 866112000,
	fortScene = 866126000,
	fortTown = 866127000,
	fleeScene = 866128000,
	koboldTown = 866129000,
	treeScene = 866130000,
	treeCourse = 866131000,
	sleepScene = 866132000,
	raidScene = 866133000,
	ekaScene = 866134000,
	gathering = 866135000,
	farewellWalk = 866136000,
	outskirtsCritters = 866137000,
	departure = 866138000,
}
tutorial.field = field

local quest = {
	prankster = 59000,
	crybaby = 59001,
	brave = 59002,
	saveCat1 = 59003,
	saveCat2 = 59004,
	wolfFight = 59005,
	becomingHero = 59006,
	critterChamps = 59007,
	heroReturn = 59008,
	snowLeopard = 59009,
	restoringHp = 59011,
	powah = 59013,
	grrr = 59015,
	liveToFight = 59016,
	grandmother = 59017,
	setOut = 59018,
	readingMaps = 59019,
	toStumpTown = beastTamer.quest.toStumpTown,
	-- Record-only QuestEx of the 866131000 course, 59017 starts on fly = 2
	course = 59021,
}

local npc = {
	arby = beastTamer.npc.arby,
	fort = beastTamer.npc.fort,
	lai = beastTamer.npc.lai,
	eka = beastTamer.npc.eka,
	granny = 9390304,
	hilga = 9390305,
	bran = 9390306,
	trappedArby = 9390467,
	woodsArby = 9390463,
}

local mob = {
	wolf = 9390931,
	kobold = 9390927,
	rottingKobold = 9390928,
	smellyKobold = 9390929,
	catTrap = 9390935,
	bramblevine = 9390936,
	-- 99,999,999 HP, it stands until ps00 ends the run
	bramblevineWall = 9390937,
}

local kSharedInstance = 0

-- Steps that spawn quest mobs or a wall: each player gets a private copy
local soloEvents: { [number]: string } = {
	[field.trapWoods] = "bt_tutorial_trap",
	[field.wolfWoods] = "bt_tutorial_wolves",
	[field.laiTown] = "bt_tutorial_lai",
	[field.powahTown] = "bt_tutorial_powah",
	[field.koboldTown] = "bt_tutorial_kobolds",
	[field.treeCourse] = "bt_tutorial_tree",
}

-- Quest.wz infoex values the end demands read
local keyDone = "1"
local returnCount = "5"
local courseTurn = "1"
local courseDone = "2"

-- quest_progress.cc keeps each demand mob's kills as 3 digits
local kMobCountDigits = 3
-- How long the far branches stay in view before the vines carry the user back up
local kCourseReturnMs = 1500
-- ps00_866131000, the Up-key portal at the tree top
local kCourseEndPortal = "ps00"

type Spawn = {
	quest: number,
	field: number,
	mob: number,
	index: number,
	need: number,
	xs: { number },
	y: number,
}

-- Positions sit above each field's Map.wz footholds
local wolves: Spawn = {
	quest = quest.wolfFight,
	field = field.wolfWoods,
	mob = mob.wolf,
	index = 0,
	need = 5,
	xs = { 380, 450, 520, 590, 660 },
	y = 50,
}
local kobolds: Spawn = {
	quest = quest.snowLeopard,
	field = field.laiTown,
	mob = mob.kobold,
	index = 0,
	need = 5,
	xs = { 200, 350, 500, 650, 800 },
	y = 0,
}
local rottingKobolds: Spawn = {
	quest = quest.powah,
	field = field.powahTown,
	mob = mob.rottingKobold,
	index = 0,
	need = 5,
	xs = { 200, 350, 500, 650, 800 },
	y = 0,
}
local smellyKobolds: Spawn = {
	quest = quest.grrr,
	field = field.koboldTown,
	mob = mob.smellyKobold,
	index = 2,
	need = 2,
	xs = { 760, 980 },
	y = 0,
}
-- Beside Arby on the 866103000 branch
local catTrap = { x = 330, y = 40 }
-- On the ground around co12, the drop that leads back up the tree
local bramblevines = { xs = { 480, 640 }, y = 0 }
-- On the ground beside the x 880 rope up to the far branches
local bramblevineWall = { x = 800, y = 0 }

type Page = { text: string, player: boolean? }

function tutorial.say(text: string): Page
	return { text = text }
end

function tutorial.me(text: string): Page
	return { text = text, player = true }
end

local function state(user: User, id: number): number
	return user:questState(id)
end

local function ex(user: User, id: number, key: string): string
	return user:questEx(id, key)
end

function tutorial.kills(user: User, questId: number, index: number): number
	local record = user:quest(questId).record
	local first = index * kMobCountDigits + 1
	return tonumber(string.sub(record, first, first + kMobCountDigits - 1)) or 0
end

-- Next on each page but the last, which the caller asks or closes
local function pages(speaker: Npc, lines: { Page }, last: number)
	for index = 1, last do
		speaker:sayNext(lines[index].text, { playerSpeaks = lines[index].player })
	end
end

-- The dialog, then the quest's start act. False when declined or refused
function tutorial.offer(speaker: Npc, q: Quest, lines: { Page }): boolean
	if q.state ~= beastTamer.kNotStarted then
		return false
	end
	pages(speaker, lines, #lines - 1)
	if not speaker:askAccept(lines[#lines].text) then
		return false
	end
	if not q:start() then
		speaker:sayOk("You can't take this on right now.")
		return false
	end
	return true
end

-- The dialog, then the quest's complete act. False when the act refused
function tutorial.finish(speaker: Npc, q: Quest, lines: { Page }): boolean
	if q.state ~= kStarted then
		return false
	end
	pages(speaker, lines, #lines - 1)
	speaker:sayOk(lines[#lines].text, { playerSpeaks = lines[#lines].player })
	if not q:complete() then
		speaker:sayOk("Make some room in your inventory first, then talk to me again.")
		return false
	end
	return true
end

-- Quest mobs spawn only in a private copy, never in the shared field
local function inCopy(user: User): boolean
	return user.instanceId ~= kSharedInstance
end

-- Into the field, through a fresh private copy when it is a solo step
local function enter(user: User, fieldId: number)
	local event = soloEvents[fieldId]
	if event ~= nil then
		user:createInstance(event, fieldId)
	else
		user:warp(fieldId)
	end
end

-- From the shared field of a solo step into the user's own copy
function tutorial.enterCopy(user: User)
	local event = soloEvents[user.fieldId]
	if event ~= nil and not inCopy(user) then
		user:createInstance(event, user.fieldId)
	end
end

local function spawnShort(user: User, spawn: Spawn)
	if user.fieldId ~= spawn.field or not inCopy(user) or state(user, spawn.quest) ~= kStarted then
		return
	end
	local missing = spawn.need - tutorial.kills(user, spawn.quest, spawn.index)
	if missing <= 0 or user.field:mobCount(spawn.mob) > 0 then
		return
	end
	for index = 1, math.min(missing, #spawn.xs) do
		user.field:spawnMobs(spawn.mob, spawn.xs[index], spawn.y)
	end
end

local function spawnTrap(user: User)
	if user.fieldId ~= field.trapWoods or not inCopy(user) or state(user, quest.saveCat1) ~= kStarted then
		return
	end
	if ex(user, quest.saveCat1, "react1") == keyDone or user.field:mobCount(mob.catTrap) > 0 then
		return
	end
	user.field:spawnMobs(mob.catTrap, catTrap.x, catTrap.y)
end

local function spawnBramblevines(user: User)
	if not inCopy(user) or ex(user, quest.course, "fly") == courseDone or user.field:mobCount(mob.bramblevine) > 0 then
		return
	end
	for _, x in bramblevines.xs do
		user.field:spawnMobs(mob.bramblevine, x, bramblevines.y)
	end
end

local function spawnBramblevineWall(user: User)
	if not inCopy(user) or ex(user, quest.course, "fly") == courseDone or user.field:mobCount(mob.bramblevineWall) > 0 then
		return
	end
	user.field:spawnMobs(mob.bramblevineWall, bramblevineWall.x, bramblevineWall.y)
end

local function removeBramblevineWall(user: User)
	if user.fieldId == field.treeCourse and user.field:mobCount(mob.bramblevineWall) > 0 then
		user.field:removeMobs(mob.bramblevineWall)
	end
end

function tutorial.spawnCatTrap(user: User)
	tutorial.enterCopy(user)
	spawnTrap(user)
end

-- A quest taken where its mobs are not goes on to their field, whose script spawns them
local function spawnFor(user: User, spawn: Spawn)
	if user.fieldId ~= spawn.field then
		tutorial.advance(user)
		return
	end
	tutorial.enterCopy(user)
	spawnShort(user, spawn)
end

function tutorial.spawnWolves(user: User)
	spawnFor(user, wolves)
end

function tutorial.spawnKobolds(user: User)
	spawnFor(user, kobolds)
end

function tutorial.spawnRottingKobolds(user: User)
	spawnFor(user, rottingKobolds)
end

-- The playable field the quest state belongs to, nil once 59019 is done
function tutorial.home(user: User): number?
	if state(user, quest.brave) < kCompleted then
		if state(user, quest.brave) == kStarted and ex(user, quest.brave, "map") == keyDone then
			return field.outskirts
		end
		return field.village
	elseif state(user, quest.saveCat1) < kCompleted then
		return field.trapWoods
	elseif state(user, quest.saveCat2) < kCompleted then
		return field.bellWoods
	elseif state(user, quest.heroReturn) == 0 then
		return field.wolfWoods
	elseif state(user, quest.restoringHp) < kCompleted then
		return field.laiTown
	elseif state(user, quest.powah) < kCompleted then
		return field.powahTown
	elseif state(user, quest.grrr) == 0 then
		return field.fortTown
	elseif state(user, quest.liveToFight) < kCompleted then
		return field.koboldTown
	elseif ex(user, quest.course, "fly") ~= courseDone then
		return field.treeCourse
	elseif state(user, quest.grandmother) < kCompleted or state(user, quest.setOut) == 0 then
		return field.gathering
	elseif state(user, quest.readingMaps) < kCompleted then
		return field.outskirtsCritters
	end
	return nil
end

-- The playable fields in order, each with the field its way out leads to
local steps = {
	{ field = field.village, exit = field.outskirts },
	{ field = field.outskirts, exit = field.trapWoods },
	{ field = field.trapWoods, exit = field.catScene },
	{ field = field.bellWoods, exit = field.wolfScene },
	{ field = field.wolfWoods, exit = field.outskirtsBack },
	{ field = field.laiTown, exit = field.invasionScene },
	{ field = field.powahTown, exit = field.fortScene },
	{ field = field.fortTown, exit = field.fleeScene },
	{ field = field.koboldTown, exit = field.treeScene },
	{ field = field.treeCourse, exit = field.sleepScene },
	{ field = field.gathering, exit = field.farewellWalk },
	{ field = field.outskirtsCritters, exit = field.departure },
}

local function stepIndex(fieldId: number?): number
	if fieldId == nil then
		return #steps + 1
	end
	for index, step in steps do
		if step.field == fieldId then
			return index
		end
	end
	return 0
end

-- True when the step of this field is done and its way out is open
local function passed(user: User, fieldId: number): boolean
	return stepIndex(tutorial.home(user)) > stepIndex(fieldId)
end

function tutorial.travel(user: User, fieldId: number)
	direction.finish(user)
	enter(user, fieldId)
end

function tutorial.goHome(user: User)
	enter(user, tutorial.home(user) or beastTamer.field.stumpTown)
end

-- A taken guardian quest teaches its mode and the mode's Ctrl attack
function tutorial.teachModes(user: User)
	if state(user, quest.snowLeopard) >= kStarted then
		beastTamer.teachMode(user, beastTamer.mode.snowLeopard)
		beastTamer.teachModeAttack(user, beastTamer.modeAttack.snowLeopard)
	end
	if state(user, quest.grrr) >= kStarted then
		beastTamer.teachMode(user, beastTamer.mode.bear)
		beastTamer.teachModeAttack(user, beastTamer.modeAttack.bear)
	end
end

-- Keeps a Beast Tamer on its step. True when this field is the step
local function enterStep(user: User, fieldId: number): boolean
	if not beastTamer.isBeastTamer(user) then
		return false
	end
	skip.toHenesys(user)
	local target = tutorial.home(user)
	if target == fieldId then
		tutorial.teachModes(user)
		tutorial.enterCopy(user)
		return true
	end
	if target == nil then
		return false
	end
	local here = stepIndex(fieldId)
	if stepIndex(target) > here then
		enter(user, steps[here].exit)
	end
	enter(user, target)
	return false
end

function tutorial.narrate(user: User, lines: { string })
	direction.begin(user)
	user:delay(500)
	for index, line in lines do
		user:monologue(line, index == #lines)
	end
	user:delay(500)
end

export type Line = { text: string, speaker: number?, player: boolean? }

function tutorial.cast(user: User, lines: { Line })
	direction.begin(user, { lock = false })
	user:delay(500)
	direction.talk(user, lines)
end

function tutorial.by(speaker: number, text: string): Line
	return { speaker = speaker, text = text }
end

function tutorial.mine(text: string): Line
	return { player = true, text = text }
end

tutorial.enter = enter
tutorial.npc = npc
tutorial.mob = mob
tutorial.quest = quest
tutorial.key = { done = keyDone, returnCount = returnCount }
tutorial.wolfCount = wolves.need

-- The field the way out of this step leads to, nil while the step is open
function tutorial.stepExit(user: User, fieldId: number): number?
	local index = stepIndex(fieldId)
	if index > 0 and passed(user, fieldId) then
		return steps[index].exit
	end
	return nil
end

-- After a quest change: once the user's step is done, on through its exit scene
function tutorial.advance(user: User)
	local exit = tutorial.stepExit(user, user.fieldId)
	if exit ~= nil then
		enter(user, exit)
	end
end

-- q59000_tuto (866101000): Granny's scolding, until 59000 is taken
function tutorial.village(user: User)
	if not beastTamer.isBeastTamer(user) or state(user, quest.prankster) ~= 0 then
		return
	end
	tutorial.cast(user, {
		tutorial.by(npc.granny, "There you are! Ms. Hilga came by. Another one of your pranks, was it?"),
		tutorial.mine("It was just a teeny little joke, Granny!"),
		tutorial.by(npc.granny, "A real hero owns up to mistakes. Come talk to me."),
	})
	direction.finish(user)
end

-- onUserEnter_866102000: leaving town proves 59002
function tutorial.outskirts(user: User)
	if state(user, quest.brave) == kStarted and ex(user, quest.brave, "map") == keyDone then
		if user:quest(quest.brave):complete() then
			user:message("You strode right out of town toward Wolf Forest. How brave!")
		end
	end
end

function tutorial.trapWoods(user: User)
	if enterStep(user, field.trapWoods) then
		spawnTrap(user)
	end
end

function tutorial.bellWoods(user: User)
	enterStep(user, field.bellWoods)
end

function tutorial.wolfWoods(user: User)
	if enterStep(user, field.wolfWoods) then
		spawnShort(user, wolves)
	end
end

function tutorial.laiTown(user: User)
	if not enterStep(user, field.laiTown) then
		return
	end
	if state(user, quest.heroReturn) == kStarted and ex(user, quest.heroReturn, "mob") ~= returnCount then
		user:quest(quest.heroReturn):setEx("mob", returnCount)
		user:message("You made it back to town! Talk to Lai.")
	end
	spawnShort(user, kobolds)
end

function tutorial.powahTown(user: User)
	if enterStep(user, field.powahTown) then
		spawnShort(user, rottingKobolds)
	end
end

function tutorial.fortTown(user: User)
	enterStep(user, field.fortTown)
end

function tutorial.koboldTown(user: User)
	if enterStep(user, field.koboldTown) then
		spawnShort(user, smellyKobolds)
	end
end

function tutorial.treeCourse(user: User)
	if not enterStep(user, field.treeCourse) then
		return
	end
	spawnBramblevines(user)
	spawnBramblevineWall(user)
	local fly = ex(user, quest.course, "fly")
	if fly == courseTurn then
		user:message("Press Up at the top of the tree to rest.")
	elseif fly ~= courseDone then
		user:message("Drop down from the tree and leap across to the far branches.")
	end
end

function tutorial.gathering(user: User)
	if not enterStep(user, field.gathering) or state(user, quest.grandmother) == kCompleted then
		return
	end
	tutorial.cast(user, {
		tutorial.by(npc.arby, "Look who finally woke up! The whole Critter Champs crew is here."),
		tutorial.by(npc.lai, "Lai, Fort, Eka and Arby. With us at your side, you're ready to go."),
		tutorial.by(npc.arby, "Say goodbye to Granny Rosanna first, okay?"),
	})
	direction.finish(user)
end

-- east00_866101000: walking out toward Wolf Forest is 59002's proof
function tutorial.leaveVillage(user: User)
	if state(user, quest.brave) == kStarted and ex(user, quest.brave, "map") ~= keyDone then
		user:quest(quest.brave):setEx("map", keyDone)
	end
	if state(user, quest.brave) >= kStarted then
		user:warp(field.outskirts)
	end
	user:message("Granny, Ms. Hilga and Bran still want a word with you.")
end

-- co00_866131000: the far branches turn the run around
function tutorial.courseTurn(user: User)
	if state(user, quest.liveToFight) ~= kCompleted then
		return
	end
	local fly = ex(user, quest.course, "fly")
	if fly ~= courseTurn and fly ~= courseDone then
		user:quest(quest.course):setEx("fly", courseTurn)
		user:message("You made it to the far branches! Lai pulls you back up the vines. Press Up at the top.")
		user:delay(kCourseReturnMs)
	end
	-- Only a fall onto co12 leads back up, so the far branches carry the user to ps00
	user:warp(field.treeCourse, kCourseEndPortal)
end

-- ps00_866131000: back at the tree top after the far branches ends the run
function tutorial.courseEnd(user: User)
	if state(user, quest.liveToFight) ~= kCompleted then
		return
	end
	local fly = ex(user, quest.course, "fly")
	if fly == courseTurn then
		user:quest(quest.course):setEx("fly", courseDone)
		fly = courseDone
	end
	if fly == courseDone then
		removeBramblevineWall(user)
		user:warp(field.sleepScene)
	end
	user:message("Leap over to the far branches first, then come back here.")
end

return tutorial
