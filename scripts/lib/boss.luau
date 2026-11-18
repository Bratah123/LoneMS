--!strict
local signals = require("lib/generated/encounter_signals")

local boss = {}

export type Mode = {
	key: string,
	label: string,
	event: string,
	difficulty: number,
	fields: { number },
	entrance: number?,
	encounter: { [string]: number }?,
	lives: Lives?,
	[string]: any,
}

export type LivesDisplay = "remainLife" | "deathCountInfo"

export type Lives = {
	count: number,
	fields: { number },
	display: LivesDisplay,
	respawn: "room"?,
}

export type ReqItem = "consume" | "hold"

export type EntryItem = {
	item: number,
	count: number,
}

export type Text = {
	menu: string?,
	notLeader: string,
	noMode: string?,
	confirm: (Mode) -> string,
	declined: string?,
	leave: string,
	stay: string?,
	notInside: string?,
	noReqItem: ((number) -> string)?,
}

export type Spec = {
	group: string,
	modes: { Mode },
	pickMode: "menu" | "entrance",
	text: Text,
	exit: "forcedReturn" | number,
	exitPortal: string?,
	returnField: number?,
	reqItem: ReqItem?,
	fightSeconds: number,
	afterClear: "loot" | "keepClock",
	lootSeconds: number?,
	showClock: boolean?,
	startOn: "enter" | "script",
	lives: Lives?,
	encounter: { [string]: number }?,
	onClear: ((Instance, Mode) -> ())?,
	onLivesGone: ((Instance, Mode) -> ())?,
}

export type Event = {
	fields: { number },
	bossEntry: string,
	timeLimit: number,
	showClock: boolean?,
	lives: Lives?,
	encounter: { [string]: number }?,
	entryItem: EntryItem?,
	returnField: number?,
	onEnter: ((Instance, User, number) -> ())?,
	onEncounterEnd: (Instance, string) -> (),
	onLivesGone: (Instance) -> (),
}

export type Boss = {
	spec: Spec,
	acceptParty: (self: Boss, npc: Npc, user: User) -> (),
	leave: (self: Boss, npc: Npc, user: User) -> (),
	event: (self: Boss, mode: Mode) -> Event,
	signal: (self: Boss, user: User, name: string) -> boolean,
	modeByField: (self: Boss, fieldId: number) -> Mode?,
	meetsGrade: (self: Boss, npc: Npc, user: User, mode: Mode) -> boolean,
}

local DEFAULT_DECLINED = "Come back when your party is ready."
local DEFAULT_NO_MODE = "There is nothing to enter from here."
local REQ_ITEM_CONSUMED = 1

local function defaultNoReqItem(itemId: number): string
	return `The party leader must carry #b#t{itemId}##k to enter.`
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
	local blocked = user:bossEntryBlocked(group, true)
	if blocked == nil then
		return true
	end
	npc:sayOk(bossEntryBlockedText(group, blocked))
	return false
end

local function modeByEntrance(spec: Spec, fieldId: number): Mode?
	for _, mode in spec.modes do
		if mode.entrance == fieldId then
			return mode
		end
	end
	return nil
end

local function modeChoices(spec: Spec): { string }
	local choices = {}
	for _, mode in spec.modes do
		table.insert(choices, `#b{mode.label}#k (Lv. {bossGradeMinLevel(spec.group, mode.difficulty)}+)`)
	end
	return choices
end

local function pickMode(spec: Spec, npc: Npc, user: User): Mode?
	if spec.pickMode == "entrance" then
		local mode = modeByEntrance(spec, user.fieldId)
		if mode == nil then
			npc:sayOk(spec.text.noMode or DEFAULT_NO_MODE)
		end
		return mode
	end
	local choice = npc:askMenu(spec.text.menu or "Which one will your party face?", modeChoices(spec))
	return spec.modes[choice + 1]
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

local function meetsGrade(self: Boss, npc: Npc, user: User, mode: Mode): boolean
	local blocked = user:bossGradeBlocked(self.spec.group, mode.difficulty, true)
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
	local itemId = bossGradeReqItem(spec.group, mode.difficulty)
	if itemId == 0 or user:hasItem(itemId) then
		return true
	end
	local noReqItem = spec.text.noReqItem or defaultNoReqItem
	npc:sayOk(noReqItem(itemId))
	return false
end

local function entryItemOf(spec: Spec, mode: Mode): EntryItem?
	if spec.reqItem ~= "consume" then
		return nil
	end
	local itemId = bossGradeReqItem(spec.group, mode.difficulty)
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
	if not boss.checkEntry(npc, user, spec.group) then
		return
	end
	if not holdsReqItem(spec, npc, user, mode) then
		return
	end
	if not npc:askYesNo(spec.text.confirm(mode)) then
		npc:sayOk(spec.text.declined or DEFAULT_DECLINED)
		return
	end
	if not self:meetsGrade(npc, user, mode) then
		return
	end
	if not holdsReqItem(spec, npc, user, mode) then
		return
	end
	user:createInstance(mode.event, nil, true)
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
	local exit = spec.exit
	local target = if type(exit) == "number" then exit else user.field.forcedReturn
	if spec.exitPortal ~= nil then
		user:warp(target, spec.exitPortal)
	else
		user:warp(target)
	end
end

local function signal(self: Boss, user: User, name: string): boolean
	local group = self.spec.group
	local ids = signals[group]
	local id = if ids ~= nil then ids[name] else nil
	if id == nil then
		log(`{user.name} sent unknown {group} signal {name} in field {user.fieldId}`)
		return false
	end
	if user.field:signalEncounter(id, user.id) then
		return true
	end
	log(`{user.name} sent {group} signal {name} in field {user.fieldId} with no encounter running`)
	return false
end

local function event(self: Boss, mode: Mode): Event
	local spec = self.spec
	local onEnter: ((Instance, User, number) -> ())? = nil
	if spec.startOn == "enter" then
		onEnter = function(instance: Instance, user: User, fieldId: number)
			if not instance.encounterRunning then
				instance:startEncounter()
			end
		end
	end
	return {
		fields = mode.fields,
		bossEntry = spec.group,
		timeLimit = spec.fightSeconds,
		showClock = spec.showClock,
		lives = mode.lives or spec.lives,
		encounter = mergedEncounter(spec, mode),
		entryItem = entryItemOf(spec, mode),
		returnField = spec.returnField,
		onEnter = onEnter,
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
	return {
		spec = spec,
		acceptParty = acceptParty,
		leave = leave,
		event = event,
		signal = signal,
		modeByField = modeByField,
		meetsGrade = meetsGrade,
	}
end

return boss
