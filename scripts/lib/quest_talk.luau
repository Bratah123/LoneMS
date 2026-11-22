--!strict
-- Quest talks as the quest window would show them: lines, Quest.wz Say sides, inline offers and NPC steps
local direction = require("lib/direction")

local questTalk = {}

local kNotStarted = 0
local kStarted = 1

export type Line = direction.Line

-- A plain string is the talking NPC's own line, { me = text } the player's
export type Page = string | Line | { me: string }

-- Next on every page, or "prev": Next on the first and NextPrev on the rest
export type Paging = "next" | "prev"

-- The fields of the binding's DialogOptions
export type Dialog = { noEsc: boolean?, playerSpeaks: boolean?, flip: boolean?, boxChat: boolean?, color: number? }

function questTalk.me(text: string): Line
	return { text = text, player = true }
end

function questTalk.by(speaker: number, text: string): Line
	return { text = text, speaker = speaker }
end

function questTalk.say(text: string): Line
	return { text = text }
end

type Button = "next" | "prev" | "ok" | "menu" | "accept" | "yesNo"

-- A string page takes the base options, a line its own speaker and voice
local function show(npc: Npc, page: Page, button: Button, base: Dialog?): boolean
	local speaker = npc
	local text: string
	-- The binding reads only the options' truthy flags
	local options: any = base
	if type(page) == "string" then
		text = page
	else
		local line = page :: any
		if line.me ~= nil then
			text = line.me
			options = { playerSpeaks = true }
		else
			text = line.text
			options = { playerSpeaks = line.player }
			local id = line.speaker
			if id ~= nil then
				speaker = npc:speaker(id)
			end
		end
	end
	if button == "accept" then
		return speaker:askAccept(text, options)
	elseif button == "yesNo" then
		return speaker:askYesNo(text, options)
	elseif button == "menu" then
		speaker:askMenuText(text, options)
	elseif button == "ok" then
		speaker:sayOk(text, options)
	elseif button == "prev" then
		speaker:sayNextPrev(text, options)
	else
		speaker:sayNext(text, options)
	end
	return true
end

-- Page arrays as the libs type them: an array of lines alone passes as well
export type Pages = { Page } | { Line }

function questTalk.lead(npc: Npc, pages: Pages, paging: Paging?, base: Dialog?)
	for index, page in pages do
		show(npc, page, if paging == "prev" and index > 1 then "prev" else "next", base)
	end
end

-- Next on every page, OK on the last
function questTalk.speak(npc: Npc, pages: Pages, base: Dialog?)
	for index, page in pages do
		show(npc, page, if index < #pages then "next" else "ok", base)
	end
end

function questTalk.close(npc: Npc, page: Page, base: Dialog?)
	show(npc, page, "ok", base)
end

local function start(npc: Npc, quest: Quest, atNpc: boolean?): boolean
	if atNpc then
		return quest:start(npc.id)
	end
	return quest:start()
end

local function complete(npc: Npc, quest: Quest, atNpc: boolean?): boolean
	if atNpc then
		return quest:complete(npc.id)
	end
	return quest:complete()
end

-- One side of a Quest.wz Say entry: the pages, the answers to its accept
export type Side = {
	pages: { Page },
	yes: { Page }?,
	no: Page?,
	-- The player speaks the side's string pages
	player: boolean?,
}

export type Talk = {
	start: Side?,
	finish: Side?,
	waiting: string?,
}

-- What a line's NPCs say where the quest window would refuse
export type Refusal = {
	-- The accept of a quest with no Say pages; none starts it at once
	ask: ((quest: Quest) -> string)?,
	-- Said on a decline that has no no page
	declined: string?,
	startFailed: string,
	completeFailed: string,
}

export type SideOptions = {
	-- The act runs for the talking NPC, not the demand's
	atNpc: boolean?,
	-- The last end page has OK when no yes lines follow
	closeLast: boolean?,
}

local function sideBase(side: Side?): Dialog
	return { playerSpeaks = if side ~= nil then side.player else nil }
end

-- A string page with #L choices is a one-choice menu, as in the quest window
function questTalk.sidePage(npc: Npc, page: Page, base: Dialog?)
	if type(page) == "string" and string.find(page, "#L", 1, true) ~= nil then
		show(npc, page, "menu", base)
	else
		show(npc, page, "next", base)
	end
end

-- The quest window's offer as a talk: pages, accept, start, answer. True once started
function questTalk.offer(npc: Npc, quest: Quest, side: Side?, refusal: Refusal, options: SideOptions?): boolean
	local base = sideBase(side)
	local declined = refusal.declined
	if side == nil or #side.pages == 0 then
		local ask = refusal.ask
		if ask ~= nil and not npc:askAccept(ask(quest)) then
			if declined ~= nil then
				npc:sayOk(declined)
			end
			return false
		end
	else
		local pages = side.pages
		for index = 1, #pages - 1 do
			questTalk.sidePage(npc, pages[index], base)
		end
		if not show(npc, pages[#pages], "accept", base) then
			local no = side.no
			if no ~= nil then
				show(npc, no, "ok", base)
			elseif declined ~= nil then
				npc:sayOk(declined)
			end
			return false
		end
	end
	if not start(npc, quest, options and options.atNpc) then
		npc:sayOk(refusal.startFailed)
		return false
	end
	local yes = if side ~= nil then side.yes else nil
	if yes ~= nil then
		questTalk.speak(npc, yes, base)
	end
	return true
end

-- The quest window's end as a talk: the pages, the act, the closing lines. True once completed
function questTalk.complete(npc: Npc, quest: Quest, side: Side?, refusal: Refusal, options: SideOptions?): boolean
	local base = sideBase(side)
	local yes = if side ~= nil then side.yes else nil
	if side ~= nil then
		local pages = side.pages
		local closeLast = options ~= nil and options.closeLast == true and yes == nil
		for index, page in pages do
			if closeLast and index == #pages then
				show(npc, page, "ok", base)
			else
				questTalk.sidePage(npc, page, base)
			end
		end
	end
	if not complete(npc, quest, options and options.atNpc) then
		npc:sayOk(refusal.completeFailed)
		return false
	end
	if yes ~= nil then
		questTalk.speak(npc, yes, base)
	end
	return true
end

-- An offer written inline: the lines, then the accept and the start
export type Offer = {
	lines: { Page },
	-- An accept after the lines; none starts the quest on the last line
	question: Page?,
	decline: Page?,
	-- Said once the quest started, OK on the last
	after: { Page }?,
	-- Said when the start act fails
	failed: Page?,
}

-- An end written inline: the demand, the lines, the act and what the script adds
export type Finish = {
	-- Said while the end demand still fails; none leaves that check to the caller
	notYet: Page?,
	lines: { Page },
	-- A yes / no before the completion
	question: Page?,
	decline: Page?,
	closing: { Page }?,
	-- Items the script gives or takes after the act, checked first
	gifts: { [number]: number }?,
	-- Items the act gives, checked first so a full tab gets the reason
	room: { [number]: number }?,
	-- EXP the rewardSummary lists that no act gives
	exp: number?,
}

-- How a line's inline talks page and what its NPCs say on a refusal
export type Voice = {
	paging: Paging?,
	-- The acts run for the talking NPC, not the demand's
	atNpc: boolean?,
	notNow: Page,
	makeRoom: Page,
}

function questTalk.offerLines(npc: Npc, quest: Quest, spec: Offer, voice: Voice): boolean
	questTalk.lead(npc, spec.lines, voice.paging)
	local question = spec.question
	if question ~= nil and not show(npc, question, "accept") then
		questTalk.close(npc, spec.decline or voice.notNow)
		return false
	end
	if not start(npc, quest, voice.atNpc) then
		questTalk.close(npc, spec.failed or voice.notNow)
		return false
	end
	local after = spec.after
	if after ~= nil and #after > 0 then
		questTalk.speak(npc, after)
	end
	return true
end

function questTalk.finishLines(npc: Npc, user: User, quest: Quest, spec: Finish, voice: Voice): boolean
	local notYet = spec.notYet
	if notYet ~= nil and not quest:canComplete() then
		questTalk.close(npc, notYet)
		return false
	end
	local gifts = spec.gifts
	local room = spec.room
	if (gifts ~= nil and not user:canExchange(gifts)) or (room ~= nil and not user:canExchange(room)) then
		questTalk.close(npc, voice.makeRoom)
		return false
	end
	questTalk.lead(npc, spec.lines, voice.paging)
	local question = spec.question
	if question ~= nil and not show(npc, question, "yesNo") then
		questTalk.close(npc, spec.decline or voice.notNow)
		return false
	end
	if not complete(npc, quest, voice.atNpc) then
		questTalk.close(npc, voice.makeRoom)
		return false
	end
	if gifts ~= nil then
		user:exchange(gifts)
	end
	local exp = spec.exp
	if exp ~= nil then
		user:gainExp(exp, true)
	end
	local closing = spec.closing
	if closing ~= nil and #closing > 0 then
		questTalk.speak(npc, closing)
	end
	return true
end

export type Handler = (npc: Npc, user: User, quest: Quest) -> ()

-- A talk table entry: what a quest's start and end scripts say
export type Sides<S, F> = {
	start: S?,
	finish: F?,
}

-- A quest's start talk; a script that names a quest with none is an error
function questTalk.startOf<S, F>(talk: { [number]: Sides<S, F> }, id: number): S
	local entry = talk[id]
	local side = if entry ~= nil then entry.start else nil
	if side == nil then
		error(`quest {id} has no start talk`)
	end
	return side
end

function questTalk.finishOf<S, F>(talk: { [number]: Sides<S, F> }, id: number): F
	local entry = talk[id]
	local side = if entry ~= nil then entry.finish else nil
	if side == nil then
		error(`quest {id} has no end talk`)
	end
	return side
end

-- A quest's inline talks by side
export type Lines = Sides<Offer, Finish>

export type Handlers = {
	start: Handler,
	finish: Handler,
	-- A bulb quest offered at the NPC that ends it: the start, then the end at once
	startThenFinish: Handler,
}

-- The start and end scripts of every quest in an inline talk table
function questTalk.handlers(talk: { [number]: Lines }, voice: Voice): Handlers
	return {
		start = function(npc: Npc, _user: User, quest: Quest)
			questTalk.offerLines(npc, quest, questTalk.startOf(talk, quest.id), voice)
		end,
		finish = function(npc: Npc, user: User, quest: Quest)
			questTalk.finishLines(npc, user, quest, questTalk.finishOf(talk, quest.id), voice)
		end,
		startThenFinish = function(npc: Npc, user: User, quest: Quest)
			if questTalk.offerLines(npc, quest, questTalk.startOf(talk, quest.id), voice) then
				questTalk.finishLines(npc, user, quest, questTalk.finishOf(talk, quest.id), voice)
			end
		end,
	}
end

export type Step = {
	quest: number,
	start: Handler?,
	finish: Handler?,
	-- While started and its end demand is not met, before the waiting line
	started: Handler?,
	-- What the NPC says while the quest is started and its end demand is not met
	waiting: string?,
}

-- Runs the first step this NPC can start or end. False when none applies
function questTalk.runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		local startStep = step.start
		if quest.state == kNotStarted and startStep ~= nil and quest:canStart(npc.id) then
			startStep(npc, user, quest)
			return true
		end
		if quest.state == kStarted then
			local finishStep = step.finish
			if finishStep ~= nil and quest:canComplete(npc.id) then
				finishStep(npc, user, quest)
				return true
			end
			local started = step.started
			if started ~= nil then
				started(npc, user, quest)
				return true
			end
			local waiting = step.waiting
			if waiting ~= nil then
				npc:sayOk(waiting)
				return true
			end
		end
	end
	return false
end

return questTalk
