--!strict
local direction = require("lib/direction")

local core = {}

core.hub = 913050010
core.ui = { window = 244, maze = 251 }
core.actQuestBase = 33120
core.actCount = 6
core.checkNpc = 1540447
core.moco = 1540446
core.epic = 1540445
core.quest = {
	invite = 33127,
	alarm = 33129,
	story = 33130,
	gate = 33294,
	inputDone = 50000,
}
core.storyKey = "black_heaven"
core.checkpointKey = "cp"
core.honor = {
	first = { 1000, 2500, 5000, 6500, 7500, 12500 },
	replay = { 500, 1000, 1000, 2000, 3000, 5000 },
}
core.inputTimeoutSeconds = 60
core.inputAttempts = 5
core.failuresBeforeEasyLotus = 5
core.failuresBeforeAirBattleSkip = 3
core.failuresBeforeStealthBypass = 6
core.voicePath = "Voice3.img/BlackHeaven/"

local expUnitAtTop = 53777
local expUnitRows = {
	{ level = 30, exp = 89 },
	{ level = 40, exp = 182 },
	{ level = 50, exp = 318 },
	{ level = 60, exp = 502 },
	{ level = 70, exp = 738 },
	{ level = 80, exp = 1030 },
	{ level = 90, exp = 1383 },
	{ level = 100, exp = 1800 },
	{ level = 110, exp = 2090 },
	{ level = 120, exp = 2420 },
	{ level = 130, exp = 2810 },
	{ level = 140, exp = 3260 },
	{ level = 150, exp = 3780 },
	{ level = 160, exp = 4390 },
	{ level = 170, exp = 5090 },
	{ level = 180, exp = 5900 },
	{ level = 190, exp = 6850 },
	{ level = 200, exp = 7940 },
}
local expUnitTopRowExp = 7940

export type Hooks = {
	onStart: ((Instance) -> ())?,
	onEnter: ((Instance, User, number) -> ())?,
	onLeave: ((Instance, number, number) -> ())?,
	onMobDie: ((Instance, number, number, number, number) -> ())?,
	onTimer: ((Instance, string) -> ())?,
	onSignal: ((Instance, string, number, any, any, any, any) -> ())?,
	onReactorHit: ((Instance, number, string, number, number, number, number, number) -> ())?,
	onReactorDestroy: ((Instance, number, string, number, number, number, number) -> ())?,
	onEncounterEnd: ((Instance, string) -> ())?,
	onBanMap: ((Instance, number, number, number) -> boolean)?,
	onShooter: ((Instance, number, string) -> ())?,
	onEnd: ((Instance, string) -> ())?,
}

export type Chapter = {
	key: string,
	entry: number,
	checkpoint: number?,
	fields: { number },
	step: number?,
	scaling: boolean?,
	timeLimit: number?,
	showClock: boolean?,
	returnTo: ("hub" | "checkpoint")?,
	deathReturns: (boolean | { [number]: number })?,
	lives: { [string]: any }?,
	encounter: { [string]: number }?,
	hooks: Hooks?,
}

export type QuestScripts = {
	s: ((Npc, User, Quest) -> ())?,
	e: ((Npc, User, Quest) -> ())?,
}

export type Act = {
	number: number,
	chapters: { Chapter },
	enter: { [string]: (User, Field) -> () }?,
	portal: { [string]: (User, Portal) -> () }?,
	quest: { [number]: QuestScripts }?,
	npc: { [string]: (Npc, User) -> () }?,
	reactor: { [string]: (User, Reactor) -> () }?,
	item: { [number]: (Npc, User, Item) -> () }?,
}

function core.actQuest(act: number): number
	return core.actQuestBase + act - 1
end

function core.clearRecord(act: number): string
	return `story.black_heaven.act{act}`
end

function core.failRecord(kind: string): string
	return `story.black_heaven.fail.{kind}`
end

function core.chapter(act: Act, key: string): Chapter?
	for _, chapter in act.chapters do
		if chapter.key == key then
			return chapter
		end
	end
	return nil
end

function core.chapterOfField(act: Act, fieldId: number): Chapter?
	for _, chapter in act.chapters do
		if table.find(chapter.fields, fieldId) ~= nil then
			return chapter
		end
	end
	return nil
end

function core.eventName(act: number, key: string): string
	return `bh{act}_{key}`
end

function core.checkpoint(user: User, act: number): string
	return user:questEx(core.actQuest(act), core.checkpointKey)
end

function core.setCheckpoint(user: User, act: number, key: string)
	user:quest(core.actQuest(act)):setEx(core.checkpointKey, key)
end

function core.clearCheckpoint(user: User, act: number)
	user:quest(core.actQuest(act)):removeEx(core.checkpointKey)
end

function core.currentAct(user: User): number?
	for act = 1, core.actCount do
		if user:questState(core.actQuest(act)) == 1 then
			return act
		end
	end
	return nil
end

function core.expUnit(level: number): number
	local rowExp = expUnitRows[1].exp
	for _, row in expUnitRows do
		if level >= row.level then
			rowExp = row.exp
		end
	end
	return math.floor(expUnitAtTop * rowExp / expUnitTopRowExp)
end

function core.exp(user: User, units: number)
	local amount = core.expUnit(user.level) * units
	user:stageClear(amount)
	user:gainExp(amount, true)
end

function core.complete(user: User, questId: number): boolean
	local quest = user:quest(questId)
	if quest.state == 2 then
		return true
	end
	if quest.state == 0 then
		quest:forceStart()
	end
	return quest:forceComplete()
end

function core.step(user: User, questId: number, done: boolean)
	if done then
		core.complete(user, questId)
		return
	end
	local quest = user:quest(questId)
	if quest.state == 0 then
		quest:forceStart()
	end
end

function core.record(user: User, questId: number, key: string, value: string)
	user:quest(questId):setEx(key, value)
end

function core.flag(user: User, questId: number)
	core.complete(user, questId)
end

function core.say(user: User, npcId: number, face: number, text: string, flip: boolean?)
	user:speaker(npcId):sayNext(`#face{face}#{text}`, { boxChat = true, noEsc = true, flip = flip })
end

function core.sayLast(user: User, npcId: number, face: number, text: string, flip: boolean?)
	user:speaker(npcId):sayOk(`#face{face}#{text}`, { boxChat = true, noEsc = true, flip = flip })
end

function core.me(user: User, text: string)
	user:speaker(core.checkNpc):sayNext(text, { noEsc = true, playerSpeaks = true })
end

function core.choice(user: User, npcId: number, face: number, text: string, options: { string }): number
	return user:speaker(npcId):askMenu(`#face{face}#{text}`, options, { boxChat = true, noEsc = true })
end

function core.ask(user: User, npcId: number, face: number, text: string): boolean
	return user:speaker(npcId):askYesNo(`#face{face}#{text}`, { boxChat = true, noEsc = true })
end

function core.voice(user: User, name: string)
	user:fieldSound(core.voicePath .. name)
end

local inputHints: { [number]: string } = {
	[0] = "Mash Space!",
	[1] = "Press Left and Right in turn!",
	[2] = "Press Ctrl when the marker is in the zone!",
	[3] = "Press Alt when the marker is in the zone!",
	[4] = "Press Down when the marker is in the zone!",
	[5] = "Mash Right!",
	[6] = "Mash Left!",
	[7] = "Press Up when the marker is in the zone!",
}
local inputHintSeconds = 5

function core.input(user: User, index: number): boolean
	local hint = inputHints[index]
	for attempt = 1, core.inputAttempts do
		direction.begin(user, { lock = false })
		if hint ~= nil then
			user:balloonMessage(if attempt == 1 then hint else `Try again. {hint}`, inputHintSeconds)
		end
		local passed = user:askDirectionInput(index, core.inputTimeoutSeconds)
		direction.finish(user)
		if passed then
			return true
		end
	end
	return false
end

function core.maze(user: User, area: string, x: number, y: number)
	user:quest(33213):setEx("area", area)
	user:quest(33213):setEx("x", tostring(x))
	user:quest(33213):setEx("y", tostring(y))
	user:setMazeArea(area, x, y)
end

function core.failures(user: User, kind: string): number
	return user:timedRecord(core.failRecord(kind), "lifetime")
end

function core.addFailure(user: User, kind: string): number
	local count = core.failures(user, kind) + 1
	user:setTimedRecord(core.failRecord(kind), "lifetime", count)
	return count
end

function core.returnField(chapter: Chapter): number
	if chapter.returnTo == "checkpoint" then
		return chapter.checkpoint or chapter.entry
	end
	return core.hub
end

function core.buildEvent(act: Act, key: string): { [string]: any }
	local chapter = core.chapter(act, key)
	assert(chapter ~= nil, `black heaven act {act.number} has no chapter {key}`)
	local event: { [string]: any } = {
		fields = chapter.fields,
		returnField = core.returnField(chapter),
		exitPortalsReturn = true,
	}
	if chapter.timeLimit ~= nil then
		event.timeLimit = chapter.timeLimit
		event.showClock = chapter.showClock ~= false
	end
	if chapter.scaling then
		event.mobScaling = "leader"
	end
	local deathReturns = chapter.deathReturns
	if type(deathReturns) == "table" then
		event.deathReturns = deathReturns
	elseif deathReturns ~= false then
		local checkpoint = chapter.checkpoint or chapter.entry
		local returns: { [number]: number } = {}
		for _, fieldId in chapter.fields do
			returns[fieldId] = checkpoint
		end
		event.deathReturns = returns
	end
	if chapter.lives ~= nil then
		event.lives = chapter.lives
	end
	if chapter.encounter ~= nil then
		event.encounter = chapter.encounter
	end
	local hooks = chapter.hooks
	if hooks ~= nil then
		for name, hook in hooks :: { [string]: any } do
			event[name] = hook
		end
	end
	return event
end

function core.enterChapter(user: User, act: Act, key: string)
	local chapter = core.chapter(act, key)
	if chapter == nil then
		log(`[BlackHeaven] act {act.number} has no chapter {key} for {user.name}`)
		return
	end
	core.setCheckpoint(user, act.number, key)
	if chapter.step ~= nil then
		core.step(user, chapter.step, false)
	end
	direction.finish(user)
	user:createInstance(core.eventName(act.number, key), chapter.entry, false)
end

function core.go(user: User, fieldId: number, portal: (number | string)?)
	direction.finish(user)
	user:warp(fieldId, portal)
end

function core.next(user: User, act: Act, key: string, units: number?)
	if units ~= nil and units > 0 then
		core.exp(user, units)
	end
	core.enterChapter(user, act, key)
end

function core.firstChapterKey(act: Act): string
	return act.chapters[1].key
end

function core.resumeAct(user: User, act: Act)
	local key = core.checkpoint(user, act.number)
	if key == "" or core.chapter(act, key) == nil then
		key = core.firstChapterKey(act)
	end
	core.enterChapter(user, act, key)
end

function core.startAct(user: User, act: Act)
	local quest = user:quest(core.actQuest(act.number))
	if quest.state == 0 then
		quest:forceStart()
	end
	core.enterChapter(user, act, core.firstChapterKey(act))
end

function core.payActClear(user: User, act: number)
	local clears = user:timedRecord(core.clearRecord(act), "lifetime")
	local honor = if clears > 0 then core.honor.replay[act] else core.honor.first[act]
	user:addHonorExp(honor)
	user:setTimedRecord(core.clearRecord(act), "lifetime", clears + 1)
end

function core.finishAct(user: User, act: number, lastStep: number?)
	local quest = user:quest(core.actQuest(act))
	if quest.state == 2 then
		return
	end
	if lastStep ~= nil then
		core.step(user, lastStep, true)
	end
	core.complete(user, core.actQuest(act))
	core.payActClear(user, act)
	user:clearTimedRecords("story.black_heaven.fail.")
	core.clearCheckpoint(user, act)
	if act == 2 then
		local medal = user:quest(33179)
		medal:setEx("no", "1")
		if medal.state == 0 then
			medal:forceStart()
		end
	elseif act == core.actCount then
		core.complete(user, core.quest.gate)
	end
end

local requireByName: (string) -> any = require :: any

function core.actByNumber(number: number): Act
	assert(number >= 1 and number <= core.actCount, `black heaven has no act {number}`)
	return requireByName(`lib/black_heaven_act{number}`) :: Act
end

function core.nextIn(user: User, act: number, key: string, units: number?)
	core.next(user, core.actByNumber(act), key, units)
end

local chapterCreateGapMs = 3000

function core.nextAfterGap(user: User, act: number, key: string)
	direction.begin(user, { lock = false })
	user:delay(chapterCreateGapMs)
	core.nextIn(user, act, key)
end

function core.enterChapterAt(user: User, act: number, key: string, fieldId: number)
	local chapter = core.chapter(core.actByNumber(act), key)
	if chapter == nil then
		log(`[BlackHeaven] act {act} has no chapter {key} for {user.name}`)
		return
	end
	core.setCheckpoint(user, act, key)
	if chapter.step ~= nil then
		core.step(user, chapter.step, false)
	end
	direction.finish(user)
	user:createInstance(core.eventName(act, key), fieldId, false)
end

function core.finishStep(user: User, questId: number, units: number)
	if user:questState(questId) == 2 then
		return
	end
	core.step(user, questId, true)
	core.exp(user, units)
end

local seenValue = "1"

function core.seen(user: User, act: number, key: string): boolean
	return user:questEx(core.actQuest(act), key) == seenValue
end

function core.markSeen(user: User, act: number, key: string)
	user:quest(core.actQuest(act)):setEx(key, seenValue)
end

function core.plain(user: User, npcId: number, text: string)
	user:speaker(npcId):sayNext(text, { noEsc = true })
end

function core.portrait(user: User, npcId: number, text: string)
	user:speaker(npcId):sayNext(text, { boxChat = true, noEsc = true })
end

function core.spawnNpc(user: User, templateId: number, x: number, y: number, flip: boolean?): number
	local object = user.field:findNpc(templateId)
	if object == 0 then
		object = user.field:spawnNpc(templateId, x, y, { flip = flip })
	end
	return object
end

function core.removeNpc(user: User, templateId: number)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:removeNpc(object)
	end
end

function core.cinematic(user: User, name: string, ms: number)
	user:showDirectionEffect(`Map/Effect2.img/blackHeavenCinematic/{name}`, ms, 0, 0, { z = 0, npc = 0, screenLayer = true })
end

function core.still(user: User, name: string, ms: number)
	user:showDirectionEffect(`Map/Effect2.img/blackHeaven/{name}`, ms, 0, 0, { z = 0, npc = 0, screenLayer = true })
end

function core.screen(user: User, name: string)
	user:screenEffect(`Map/Effect2.img/blackHeaven/{name}`)
end

function core.flagOf(state: { [string]: any }?, key: string): boolean
	return state ~= nil and state[key] == true
end

function core.numberOf(state: { [string]: any }?, key: string): number
	if state == nil then
		return 0
	end
	local value = state[key]
	if type(value) == "number" then
		return value
	end
	return 0
end

function core.isStoryField(fieldId: number): boolean
	return fieldId >= 350000000 and fieldId < 351000000
end

function core.actOfField(fieldId: number): number?
	local block = fieldId // 10000
	if block >= 35001 and block <= 35006 then
		return block - 35000
	end
	return nil
end

function core.publicEntryAllowed(user: User, act: Act, fieldId: number): boolean
	if user.instanceId ~= 0 then
		return true
	end
	local key = core.checkpoint(user, act.number)
	local chapter = core.chapter(act, key)
	if chapter ~= nil and (chapter.checkpoint or chapter.entry) == fieldId and user:questState(core.actQuest(act.number)) == 1 then
		core.enterChapter(user, act, key)
		return false
	end
	if user.isTester then
		return true
	end
	core.go(user, core.hub)
	return false
end

return core
