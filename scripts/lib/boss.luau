--!strict
local signals = require("lib/generated/encounter_signals")

local boss = {}

export type Mode = {
	key: string,
	label: string,
	event: string,
	difficulty: number?,
	fields: { number },
	entrance: number?,
	entranceNpc: number?,
	menuChoice: string?,
	group: string?,
	returnField: number?,
	encounter: { [string]: number }?,
	lives: Lives?,
	deathReturns: { [number]: number }?,
	keepItemsIn: number?,
	fightSeconds: number?,
	[string]: any,
}

export type LivesDisplay = "remainLife" | "deathCountInfo" | "none"

export type LivesPool = "perMember" | "shared"

export type Lives = {
	count: number | "field",
	pool: LivesPool?,
	fields: { number },
	display: LivesDisplay,
	respawn: "room"?,
}

export type ReqItem = "consume" | "hold" | "eachMember"

export type EntryItem = {
	item: number,
	count: number,
}

export type Text = {
	menu: string?,
	menuCancel: string?,
	notLeader: string,
	noMode: string?,
	confirm: ((Mode) -> string)?,
	entering: ((Mode) -> string)?,
	declined: string?,
	leave: string,
	stay: string?,
	notInside: string?,
	noReqItem: ((number) -> string)?,
	noReqItemMember: ((string, number) -> string)?,
}

export type ExitChooser = (user: User, mode: Mode, cleared: boolean) -> number

export type SharedRoom = {
	capacity: number,
	entryPortal: string?,
	busyText: string,
	fullText: string,
}

export type OutsideReactors = {
	field: number,
	names: { string },
	idle: number,
	busy: number,
}

export type Spec = {
	group: string,
	modes: { Mode },
	pickMode: "menu" | "entrance" | "entranceMenu",
	menuOrder: { string }?,
	text: Text,
	exit: "forcedReturn" | number | ExitChooser,
	exitPortal: string?,
	returnField: number?,
	reqItem: ReqItem?,
	fightSeconds: number?,
	afterClear: "loot" | "keepClock",
	lootSeconds: number?,
	showClock: boolean?,
	strictPortals: boolean?,
	startOn: "enter" | "script",
	lives: Lives?,
	encounter: { [string]: number }?,
	removeItems: { number }?,
	clearDiseases: { number }?,
	drainFields: { number }?,
	nonLethalDrainFields: { number }?,
	reviveOnWarp: boolean?,
	sharedRoom: SharedRoom?,
	outsideReactors: OutsideReactors?,
	partyQuest: { [string]: any }?,
	stages: { { [string]: any } }?,
	grantSkills: { [number]: number }?,
	onEnter: ((Instance, User, Mode, number) -> ())?,
	onMobDie: ((Instance, Mode, number, number, number, number, number, number, boolean) -> ())?,
	onClear: ((Instance, Mode) -> ())?,
	onLivesGone: ((Instance, Mode) -> ())?,
	onStageEnter: ((Instance, User, Mode, number) -> ())?,
	onStageClear: ((Instance, Mode, number) -> ())?,
	onTimer: ((Instance, Mode, string) -> ())?,
	onReactorHit: ((Instance, Mode, number, string, number, number, number, number, number) -> ())?,
	onSignal: ((Instance, Mode, string, number, ...any) -> ())?,
}

export type Event = {
	fields: { number },
	bossEntry: string,
	timeLimit: number?,
	showClock: boolean?,
	strictPortals: boolean?,
	lives: Lives?,
	encounter: { [string]: number }?,
	entryItem: EntryItem?,
	returnField: number?,
	deathReturns: { [number]: number }?,
	clearDiseases: { number }?,
	drainFields: { number }?,
	nonLethalDrainFields: { number }?,
	reviveOnWarp: boolean?,
	sharedRoom: SharedRoom?,
	outsideReactors: OutsideReactors?,
	partyQuest: { [string]: any }?,
	stages: { { [string]: any } }?,
	grantSkills: { [number]: number }?,
	onEnter: ((Instance, User, number) -> ())?,
	onMobDie: ((Instance, number, number, number, number, number, number, number) -> ())?,
	onEncounterEnd: (Instance, string) -> (),
	onLivesGone: (Instance) -> (),
	onStageEnter: ((Instance, User, number) -> ())?,
	onStageClear: ((Instance, number) -> ())?,
	onTimer: ((Instance, string) -> ())?,
	onReactorHit: ((Instance, number, string, number, number, number, number, number) -> ())?,
	onSignal: ((Instance, string, number, ...any) -> ())?,
}

export type Boss = {
	spec: Spec,
	acceptParty: (self: Boss, npc: Npc, user: User) -> (),
	leave: (self: Boss, npc: Npc, user: User) -> (),
	event: (self: Boss, mode: Mode) -> Event,
	signal: (self: Boss, user: User, name: string, detail: number?) -> boolean,
	modeByField: (self: Boss, fieldId: number) -> Mode?,
	meetsGrade: (self: Boss, npc: Npc, user: User, mode: Mode) -> boolean,
	openDoor: (self: Boss, user: User) -> (),
}

local DEFAULT_DECLINED = "Come back when your party is ready."
local DEFAULT_NO_MODE = "There is nothing to enter from here."
local REQ_ITEM_CONSUMED = 1
local REQ_ITEM_TAKEN_STATE = "bossReqItemTaken"
local SIGNAL_DETAIL_UNIT = 4294967296
local MAX_SIGNAL_DETAIL = 2097151
local MISSING_REQ_ITEM_NOTICE = "You no longer carry the item needed to enter, so you were sent back."

local function defaultNoReqItem(itemId: number): string
	return `The party leader must carry #b#t{itemId}##k to enter.`
end

local function defaultNoReqItemMember(name: string, itemId: number): string
	return `Party member #b{name}#k does not have #i{itemId}# #t{itemId}#.`
end

local function timesText(count: number): string
	if count == 1 then
		return "1 time"
	end
	return `{count} times`
end

function boss.entriesText(user: User, group: string): string
	local left = user:bossEntriesLeft(group)
	return `{timesText(left)} out of {user:bossEntryLimit(group)} {bossEntryResetText(group)}`
end

function boss.checkEntry(npc: Npc, user: User, group: string): boolean
	if #user:partyMembers(true) < #user:partyMembers() then
		npc:sayOk("Please enter once your entire party has gathered.")
		return false
	end
	local refusal = user:bossEntryRefusal(group, true)
	if refusal == nil then
		return true
	end
	npc:sayOk(refusal)
	return false
end

local function groupOf(spec: Spec, mode: Mode): string
	return mode.group or spec.group
end

local function modeByEntrance(spec: Spec, fieldId: number): Mode?
	for _, mode in spec.modes do
		if mode.entrance == fieldId then
			return mode
		end
	end
	return nil
end

local function modesAtEntrance(spec: Spec, fieldId: number): { Mode }
	local modes = {}
	for _, mode in spec.modes do
		if mode.entrance == fieldId then
			table.insert(modes, mode)
		end
	end
	return modes
end

local function fieldLevelFloor(mode: Mode): number
	return fieldLevelLimit(mode.fields[1]) or 0
end

local function minLevelOf(spec: Spec, mode: Mode): number
	local difficulty = mode.difficulty
	if difficulty == nil then
		return fieldLevelFloor(mode)
	end
	return bossGradeMinLevel(groupOf(spec, mode), difficulty)
end

local function reqItemOf(spec: Spec, mode: Mode): number
	local difficulty = mode.difficulty
	if difficulty == nil then
		return 0
	end
	return bossGradeReqItem(groupOf(spec, mode), difficulty)
end

local function modeChoice(mode: Mode, minLevel: number): string
	local menuChoice = mode.menuChoice
	if menuChoice ~= nil then
		return `#b{string.format(menuChoice, minLevel)}#k`
	end
	return `#b{mode.label}#k (Lv. {minLevel}+)`
end

local function menuRank(order: { string }, mode: Mode, fallback: number): number
	local rank = table.find(order, mode.key)
	if rank == nil then
		return #order + fallback
	end
	return rank
end

local function menuModes(spec: Spec, modes: { Mode }): { Mode }
	local order = spec.menuOrder
	if order == nil then
		return modes
	end
	local ranks: { [Mode]: number } = {}
	for index, mode in modes do
		ranks[mode] = menuRank(order, mode, index)
	end
	local ordered = table.clone(modes)
	table.sort(ordered, function(left: Mode, right: Mode): boolean
		return ranks[left] < ranks[right]
	end)
	return ordered
end

local function modeChoices(spec: Spec, modes: { Mode }): { string }
	local choices = {}
	for _, mode in modes do
		table.insert(choices, modeChoice(mode, minLevelOf(spec, mode)))
	end
	local menuCancel = spec.text.menuCancel
	if menuCancel ~= nil then
		table.insert(choices, `#b{menuCancel}#k`)
	end
	return choices
end

local function askMode(spec: Spec, npc: Npc, modes: { Mode }): Mode?
	local ordered = menuModes(spec, modes)
	local choice = npc:askMenu(spec.text.menu or "Which one will your party face?", modeChoices(spec, ordered))
	return ordered[choice + 1]
end

local function pickMode(spec: Spec, npc: Npc, user: User): Mode?
	if spec.pickMode == "entrance" then
		local mode = modeByEntrance(spec, user.fieldId)
		if mode == nil then
			npc:sayOk(spec.text.noMode or DEFAULT_NO_MODE)
		end
		return mode
	end
	if spec.pickMode == "entranceMenu" then
		local modes = modesAtEntrance(spec, user.fieldId)
		if #modes == 0 then
			npc:sayOk(spec.text.noMode or DEFAULT_NO_MODE)
			return nil
		end
		if #modes == 1 then
			return modes[1]
		end
		return askMode(spec, npc, modes)
	end
	return askMode(spec, npc, spec.modes)
end

local function copyEncounter(source: { [string]: number }?, into: { [string]: number })
	if source == nil then
		return
	end
	for key, value in source do
		into[key] = value
	end
end

local function mergedEncounter(spec: Spec, mode: Mode): { [string]: number }?
	if spec.encounter == nil and mode.encounter == nil then
		return nil
	end
	local merged: { [string]: number } = {}
	copyEncounter(spec.encounter, merged)
	copyEncounter(mode.encounter, merged)
	return merged
end

local function modeByField(self: Boss, fieldId: number): Mode?
	for _, mode in self.spec.modes do
		if table.find(mode.fields, fieldId) ~= nil then
			return mode
		end
	end
	return nil
end

local function gradeBlocked(spec: Spec, user: User, mode: Mode): string?
	local difficulty = mode.difficulty
	if difficulty == nil then
		return user:partyMemberBelowLevel(fieldLevelFloor(mode))
	end
	return user:bossGradeBlocked(groupOf(spec, mode), difficulty, true)
end

local function meetsGrade(self: Boss, npc: Npc, user: User, mode: Mode): boolean
	local blocked = gradeBlocked(self.spec, user, mode)
	if blocked == nil then
		return true
	end
	npc:sayOk(`#b{blocked}#k does not meet the requirements for #b{mode.label}#k.`)
	return false
end

local function holdsReqItem(spec: Spec, npc: Npc, user: User, mode: Mode): boolean
	if spec.reqItem == nil then
		return true
	end
	local itemId = reqItemOf(spec, mode)
	if itemId == 0 then
		return true
	end
	if spec.reqItem == "eachMember" then
		local lacking = user:partyMemberLacking(itemId)
		if lacking == nil then
			return true
		end
		local noReqItemMember = spec.text.noReqItemMember or defaultNoReqItemMember
		npc:sayOk(noReqItemMember(lacking, itemId))
		return false
	end
	if user:hasItem(itemId) then
		return true
	end
	local noReqItem = spec.text.noReqItem or defaultNoReqItem
	npc:sayOk(noReqItem(itemId))
	return false
end

local function takeMemberReqItem(spec: Spec, mode: Mode, instance: Instance, user: User): boolean
	if spec.reqItem ~= "eachMember" then
		return true
	end
	local itemId = reqItemOf(spec, mode)
	if itemId == 0 then
		return true
	end
	local taken: { [number]: boolean } = instance.state[REQ_ITEM_TAKEN_STATE] or {}
	instance.state[REQ_ITEM_TAKEN_STATE] = taken
	if taken[user.id] then
		return true
	end
	if not user:removeItem(itemId, REQ_ITEM_CONSUMED) then
		log(`{user.name} reached {groupOf(spec, mode)} without {itemId} and is sent out`)
		user:message(MISSING_REQ_ITEM_NOTICE)
		instance:warp(user.id, mode.returnField or spec.returnField or user.field.forcedReturn)
		return false
	end
	taken[user.id] = true
	return true
end

local function entryItemOf(spec: Spec, mode: Mode): EntryItem?
	if spec.reqItem ~= "consume" then
		return nil
	end
	local itemId = reqItemOf(spec, mode)
	if itemId == 0 then
		return nil
	end
	return { item = itemId, count = REQ_ITEM_CONSUMED }
end

local function acceptParty(self: Boss, npc: Npc, user: User)
	local spec = self.spec
	if not user.partyLeader then
		npc:sayOk(spec.text.notLeader)
		return
	end
	local mode = pickMode(spec, npc, user)
	if mode == nil then
		return
	end
	if not self:meetsGrade(npc, user, mode) then
		return
	end
	if not boss.checkEntry(npc, user, groupOf(spec, mode)) then
		return
	end
	if not holdsReqItem(spec, npc, user, mode) then
		return
	end
	local confirm = spec.text.confirm
	if confirm ~= nil and not npc:askYesNo(confirm(mode)) then
		npc:sayOk(spec.text.declined or DEFAULT_DECLINED)
		return
	end
	if not self:meetsGrade(npc, user, mode) then
		return
	end
	if not holdsReqItem(spec, npc, user, mode) then
		return
	end
	local entering = spec.text.entering
	if entering ~= nil then
		npc:sayNext(entering(mode))
	end
	user:createInstance(mode.event, nil, true)
end

local function takeAllOf(user: User, itemId: number)
	local held = user:itemCount(itemId)
	if held > 0 then
		user:removeItem(itemId, held)
	end
end

local function takeRemoveItems(spec: Spec, user: User)
	local removeItems = spec.removeItems
	if removeItems == nil then
		return
	end
	for _, itemId in removeItems do
		takeAllOf(user, itemId)
	end
end

local function exitTarget(self: Boss, user: User): number
	local exit = self.spec.exit
	if type(exit) == "number" then
		return exit
	end
	if type(exit) == "function" then
		local mode = self:modeByField(user.fieldId)
		if mode ~= nil then
			return exit(user, mode, user.field.encounterCleared)
		end
		log(`{user.name} left {self.spec.group} from field {user.fieldId}, which belongs to no mode`)
	end
	return user.field.forcedReturn
end

local function leave(self: Boss, npc: Npc, user: User)
	local spec = self.spec
	if spec.text.notInside ~= nil and self:modeByField(user.fieldId) == nil then
		npc:sayOk(spec.text.notInside)
		return
	end
	if not npc:askYesNo(spec.text.leave) then
		if spec.text.stay ~= nil then
			npc:sayOk(spec.text.stay)
		end
		return
	end
	local target = exitTarget(self, user)
	takeRemoveItems(spec, user)
	if spec.exitPortal ~= nil then
		user:warp(target, spec.exitPortal)
	else
		user:warp(target)
	end
end

local function signal(self: Boss, user: User, name: string, detail: number?): boolean
	local group = self.spec.group
	local ids = signals[group]
	local id = if ids ~= nil then ids[name] else nil
	if id == nil then
		log(`{user.name} sent unknown {group} signal {name} in field {user.fieldId}`)
		return false
	end
	local value = user.id
	if detail ~= nil then
		if detail < 0 or detail > MAX_SIGNAL_DETAIL or detail ~= math.floor(detail) then
			log(`{user.name} sent {group} signal {name} with detail {detail}, which is no small whole number`)
			return false
		end
		value += detail * SIGNAL_DETAIL_UNIT
	end
	if user.field:signalEncounter(id, value) then
		return true
	end
	log(`{user.name} sent {group} signal {name} in field {user.fieldId}, which the encounter refused or no encounter runs for`)
	return false
end

local function entranceNpcAt(spec: Spec, fieldId: number): number?
	for _, mode in modesAtEntrance(spec, fieldId) do
		if mode.entranceNpc ~= nil then
			return mode.entranceNpc
		end
	end
	return nil
end

local function openDoor(self: Boss, user: User)
	local entranceNpc = entranceNpcAt(self.spec, user.fieldId)
	if entranceNpc == nil then
		log(`{user.name} used a {self.spec.group} door in field {user.fieldId}, which is no entrance with an entrance NPC`)
		return
	end
	user:openNpc(entranceNpc)
end

local function needsOnEnter(spec: Spec): boolean
	return spec.startOn == "enter"
		or spec.removeItems ~= nil
		or spec.onEnter ~= nil
		or spec.reqItem == "eachMember"
end

local function enterHook(spec: Spec, mode: Mode): ((Instance, User, number) -> ())?
	if not needsOnEnter(spec) then
		return nil
	end
	return function(instance: Instance, user: User, fieldId: number)
		if not takeMemberReqItem(spec, mode, instance, user) then
			return
		end
		if spec.startOn == "enter" and not instance.encounterRunning then
			instance:startEncounter()
		end
		if fieldId ~= mode.keepItemsIn then
			takeRemoveItems(spec, user)
		end
		local onEnter = spec.onEnter
		if onEnter ~= nil then
			onEnter(instance, user, mode, fieldId)
		end
	end
end

local function fieldsInMode(fields: { number }?, mode: Mode): { number }?
	if fields == nil then
		return nil
	end
	local inMode: { number } = {}
	for _, fieldId in fields do
		if table.find(mode.fields, fieldId) ~= nil then
			table.insert(inMode, fieldId)
		end
	end
	if #inMode == 0 then
		return nil
	end
	return inMode
end

local function drainFieldsOf(spec: Spec, mode: Mode): { number }?
	return fieldsInMode(spec.drainFields, mode)
end

local MOB_DIED_UNREWARDED = 0

local function mobDieHook(spec: Spec, mode: Mode): ((Instance, number, number, number, number, number, number, number) -> ())?
	local onMobDie = spec.onMobDie
	if onMobDie == nil then
		return nil
	end
	return function(instance: Instance, templateId: number, fieldId: number, killer: number, mobId: number, x: number, y: number, rewarded: number)
		onMobDie(instance, mode, fieldId, templateId, killer, mobId, x, y, rewarded ~= MOB_DIED_UNREWARDED)
	end
end

local function stageEnterHook(spec: Spec, mode: Mode): ((Instance, User, number) -> ())?
	local onStageEnter = spec.onStageEnter
	if onStageEnter == nil then
		return nil
	end
	return function(instance: Instance, user: User, stage: number)
		onStageEnter(instance, user, mode, stage)
	end
end

local function stageClearHook(spec: Spec, mode: Mode): ((Instance, number) -> ())?
	local onStageClear = spec.onStageClear
	if onStageClear == nil then
		return nil
	end
	return function(instance: Instance, stage: number)
		onStageClear(instance, mode, stage)
	end
end

local function timerHook(spec: Spec, mode: Mode): ((Instance, string) -> ())?
	local onTimer = spec.onTimer
	if onTimer == nil then
		return nil
	end
	return function(instance: Instance, name: string)
		onTimer(instance, mode, name)
	end
end

local function reactorHitHook(spec: Spec, mode: Mode): ((Instance, number, string, number, number, number, number, number) -> ())?
	local onReactorHit = spec.onReactorHit
	if onReactorHit == nil then
		return nil
	end
	return function(instance: Instance, templateId: number, name: string, fieldId: number, characterId: number, reactorState: number, x: number, y: number)
		onReactorHit(instance, mode, templateId, name, fieldId, characterId, reactorState, x, y)
	end
end

local function signalHook(spec: Spec, mode: Mode): ((Instance, string, number, ...any) -> ())?
	local onSignal = spec.onSignal
	if onSignal == nil then
		return nil
	end
	return function(instance: Instance, name: string, characterId: number, ...: any)
		onSignal(instance, mode, name, characterId, ...)
	end
end

local function timeLimitOf(spec: Spec, mode: Mode): number?
	if spec.partyQuest ~= nil then
		if mode.fightSeconds ~= nil then
			error(`{spec.group} mode {mode.key} sets fightSeconds, but its partyQuest.timeLimit owns the clock`)
		end
		return nil
	end
	return mode.fightSeconds or spec.fightSeconds
end

local function event(self: Boss, mode: Mode): Event
	local spec = self.spec
	return {
		fields = mode.fields,
		bossEntry = groupOf(spec, mode),
		timeLimit = timeLimitOf(spec, mode),
		showClock = spec.showClock,
		strictPortals = spec.strictPortals,
		lives = mode.lives or spec.lives,
		encounter = mergedEncounter(spec, mode),
		entryItem = entryItemOf(spec, mode),
		returnField = mode.returnField or spec.returnField,
		deathReturns = mode.deathReturns,
		clearDiseases = spec.clearDiseases,
		drainFields = drainFieldsOf(spec, mode),
		nonLethalDrainFields = fieldsInMode(spec.nonLethalDrainFields, mode),
		reviveOnWarp = spec.reviveOnWarp,
		sharedRoom = spec.sharedRoom,
		outsideReactors = spec.outsideReactors,
		partyQuest = spec.partyQuest,
		stages = spec.stages,
		grantSkills = spec.grantSkills,
		onEnter = enterHook(spec, mode),
		onMobDie = mobDieHook(spec, mode),
		onStageEnter = stageEnterHook(spec, mode),
		onStageClear = stageClearHook(spec, mode),
		onTimer = timerHook(spec, mode),
		onReactorHit = reactorHitHook(spec, mode),
		onSignal = signalHook(spec, mode),
		onEncounterEnd = function(instance: Instance, result: string)
			if result ~= "cleared" then
				instance:finish()
				return
			end
			local lootSeconds = spec.lootSeconds
			if spec.afterClear == "loot" and lootSeconds ~= nil then
				instance:setTimeLimit(lootSeconds)
			end
			local onClear = spec.onClear
			if onClear ~= nil then
				onClear(instance, mode)
			end
		end,
		onLivesGone = function(instance: Instance)
			local onLivesGone = spec.onLivesGone
			if onLivesGone ~= nil then
				onLivesGone(instance, mode)
			else
				instance:finish()
			end
		end,
	}
end

function boss.define(spec: Spec): Boss
	if spec.partyQuest ~= nil then
		if spec.fightSeconds ~= nil then
			error(`{spec.group} sets both partyQuest and fightSeconds; partyQuest.timeLimit owns the clock`)
		end
		if spec.afterClear ~= "keepClock" then
			error(`{spec.group} sets partyQuest, so afterClear must be "keepClock"`)
		end
	end
	return {
		spec = spec,
		acceptParty = acceptParty,
		leave = leave,
		event = event,
		signal = signal,
		modeByField = modeByField,
		meetsGrade = meetsGrade,
		openDoor = openDoor,
	}
end

return boss
