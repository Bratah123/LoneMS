--!strict
-- The Beast Tamer's Ariant and Magatia arc (59190-59237): steps, portals, labs and scenes
local talk = require("lib/beast_tamer_ossyria_talk")

local ossyria = {}

ossyria.kNotStarted = 0
ossyria.kStarted = 1
ossyria.kCompleted = 2

-- The Quest.wz infoex key of 59232, 59233 and 59236
ossyria.clear = "clear"
ossyria.done = "1"

ossyria.quest = {
	conspirarkarium = 59190,
	tripleVoltCrisis = 59191,
	information1 = 59192,
	information2 = 59193,
	information3 = 59194,
	fightMissing1 = 59195,
	fightMissing2 = 59196,
	terribleExperiment = 59221,
	offer1 = 59222,
	offer2 = 59223,
	pact1 = 59224,
	pact2 = 59225,
	labSearch = 59226,
	zenumistSecret1 = 59227,
	zenumistSecret2 = 59228,
	cardKey1 = 59229,
	cardKey2 = 59230,
	cardKey3 = 59231,
	theMissing1 = 59232,
	theMissing2 = 59233,
	offToAlcadno = 59234,
	rescue1 = 59235,
	rescue2 = 59236,
	tripleVolt = 59237,
	searchingWillpower = 59262,
}

ossyria.npc = {
	neinheart = 1101002,
	vincent = 9390362,
	victor = 9390363,
	bobo = 9390364,
	apexSlave = 9390366,
	apex = 9390379,
	agent = 9390368,
	ladderAgent = 9390458,
	cellAgent = 9390459,
	alcadnoAgent = 9390460,
	vickyCell = 9390369,
	vickyLab = 9390370,
	croak = 9390371,
	vincentLab = 9390462,
	alchemV = 9390377,
	carson = 2111000,
	maed = 2111001,
}

ossyria.mob = {
	bobo = 9390938,
	bioVictim = 9390922,
	tripleRumo = 3110303,
	mechaVictim = 9390923,
	mutae = 5110300,
	alchemV = 9390924,
}

ossyria.item = {
	secretNote = 4034030,
}

ossyria.field = {
	ereve = 130000000,
	magatia = 261000000,
	ariant = 260000200,
	boboRoom = 260000203,
	boboHideout = 866600000,
	zenumistHall = 261010000,
	ladderRoom = 261010001,
	unit103 = 261010003,
	vickyCell = 866602000,
	hiddenLab1 = 866603000,
	hiddenLab2 = 866604000,
	alcadnoRoom = 261020000,
	alcadnoPath = 866605000,
	alchemField = 866606000,
	freedScene = 866010671,
	cellScene = 866010672,
	alcadnoScene = 866010673,
	ambushScene = 866010674,
	homeScene = 866010675,
}

-- QuestEx key on 59228 that marks the cell scene as seen
ossyria.cellSeen = "cell"

local kComeBack = "Come back when you're ready."
local kRoom = "Make some room in your inventory, then talk to me again."

type Handler = (npc: Npc, user: User, quest: Quest) -> ()
type Step = { by: number?, to: number?, start: Handler?, finish: Handler? }

local steps: { [number]: talk.Talk } = talk.steps

local function textOf(line: talk.Line): (string, boolean)
	if type(line) == "string" then
		return line, false
	end
	return line.me, true
end

local function sayLine(npc: Npc, line: talk.Line, last: boolean)
	local text, me = textOf(line)
	if last then
		npc:sayOk(text, { playerSpeaks = me })
	else
		npc:sayNext(text, { playerSpeaks = me })
	end
end

function ossyria.say(npc: Npc, lines: { talk.Line })
	for index, line in lines do
		sayLine(npc, line, index == #lines)
	end
end

function ossyria.waiting(npc: Npc, questId: number): boolean
	local entry = steps[questId]
	local line = if entry ~= nil then entry.waiting else nil
	if line == nil then
		return false
	end
	npc:sayOk(line)
	return true
end

-- The quest window's offer as a talk: pages, accept, start. True once started
function ossyria.offer(npc: Npc, quest: Quest, side: talk.Side?): boolean
	if side == nil or #side.pages == 0 then
		if not npc:askAccept(`Will you take on #b{quest.name}#k?`) then
			return false
		end
	else
		local pages = side.pages
		for index = 1, #pages - 1 do
			sayLine(npc, pages[index], false)
		end
		local text, me = textOf(pages[#pages])
		if not npc:askAccept(text, { playerSpeaks = me }) then
			local no = side.no
			if no ~= nil then
				sayLine(npc, no, true)
			end
			return false
		end
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
		return false
	end
	local yes = if side ~= nil then side.yes else nil
	if yes ~= nil then
		ossyria.say(npc, yes)
	end
	return true
end

-- The quest window's end as a talk: pages, the act, closing lines. True once completed
function ossyria.complete(npc: Npc, quest: Quest, side: talk.Side?): boolean
	local yes = if side ~= nil then side.yes else nil
	if side ~= nil then
		local pages = side.pages
		for index, page in pages do
			sayLine(npc, page, yes == nil and index == #pages)
		end
	end
	if not quest:complete() then
		npc:sayOk(kRoom)
		return false
	end
	if yes ~= nil then
		ossyria.say(npc, yes)
	end
	return true
end

local function offerQuest(npc: Npc, user: User, quest: Quest)
	if quest.state == ossyria.kStarted then
		ossyria.waiting(npc, quest.id)
		return
	end
	if quest.state == ossyria.kNotStarted then
		local entry = steps[quest.id]
		ossyria.offer(npc, quest, if entry ~= nil then entry.start else nil)
	end
end

local function finishQuest(npc: Npc, user: User, quest: Quest)
	if quest.state ~= ossyria.kStarted then
		return
	end
	local entry = steps[quest.id]
	ossyria.complete(npc, quest, if entry ~= nil then entry.finish else nil)
end

-- A talk-only step that starts and ends at one NPC in one conversation
local function offerAndFinish(npc: Npc, user: User, quest: Quest)
	if quest.state == ossyria.kNotStarted then
		offerQuest(npc, user, quest)
	end
	local started = user:quest(quest.id)
	if started.state == ossyria.kStarted and started:canComplete(npc.id) then
		finishQuest(npc, user, started)
	end
end

local function hasNoteRoom(user: User): boolean
	return user:hasItem(ossyria.item.secretNote) or user:canHold(ossyria.item.secretNote)
end

-- 59195's act takes the note no act gives, so the start hands it over
local function offerNote(npc: Npc, user: User, quest: Quest)
	if quest.state == ossyria.kNotStarted and not hasNoteRoom(user) then
		npc:sayOk("Make room in your #bEtc#k inventory first. The informant's note won't fit.")
		return
	end
	offerQuest(npc, user, quest)
	if user:questState(quest.id) ~= ossyria.kStarted then
		return
	end
	if not user:hasItem(ossyria.item.secretNote) and user:gainItem(ossyria.item.secretNote) then
		npc:sayOk(talk.noteHint)
	end
end

-- 59232's nextQuest prompt is dropped while this talk is open, so Croak offers 59233 here
local function finishTheMissing1(npc: Npc, user: User, quest: Quest)
	finishQuest(npc, user, quest)
	local following = user:quest(ossyria.quest.theMissing2)
	if user:questState(quest.id) == ossyria.kCompleted and following.state == ossyria.kNotStarted then
		offerQuest(npc, user, following)
	end
end

local function offerAlcadno(npc: Npc, user: User, quest: Quest)
	local wasNew = quest.state == ossyria.kNotStarted
	offerQuest(npc, user, quest)
	if wasNew and user:questState(quest.id) == ossyria.kStarted then
		user:warp(ossyria.field.alcadnoScene)
	end
end

function ossyria.alchemReady(user: User): boolean
	return user:questEx(ossyria.quest.rescue2, ossyria.clear) == ossyria.done
end

-- 59237 starts only while 59236 is open, so 59236 waits for it
local function finishRescue2(npc: Npc, user: User, quest: Quest)
	if quest.state ~= ossyria.kStarted then
		return
	end
	if user:questState(ossyria.quest.tripleVolt) ~= ossyria.kCompleted then
		if not ossyria.alchemReady(user) then
			ossyria.waiting(npc, quest.id)
			return
		end
		if npc:askYesNo(`{talk.alcadno.lockedOut}\r\n\r\n{talk.alcadno.goBack}`) then
			user:createInstance("bt_alcadno_lab", ossyria.field.alchemField)
		end
		return
	end
	finishQuest(npc, user, quest)
	if user:questState(quest.id) == ossyria.kCompleted then
		user:warp(ossyria.field.homeScene)
	end
end

local function finishTripleVolt(npc: Npc, user: User, quest: Quest)
	finishQuest(npc, user, quest)
	if user:questState(quest.id) == ossyria.kCompleted then
		user:warp(ossyria.field.alcadnoRoom, "tohidden")
	end
end

-- 59224's act names transferField 261000000 sec01, which a script applies itself
local function finishPact1(npc: Npc, user: User, quest: Quest)
	finishQuest(npc, user, quest)
	if user:questState(quest.id) == ossyria.kCompleted then
		user:warp(ossyria.field.magatia, "sec01")
	end
end

-- An end whose NPC also stands where the step begins: it waits for the field the text names
local function finishInField(fieldId: number): Handler
	return function(npc: Npc, user: User, quest: Quest)
		if user.fieldId ~= fieldId then
			ossyria.waiting(npc, quest.id)
			return
		end
		finishQuest(npc, user, quest)
	end
end

local q = ossyria.quest
local n = ossyria.npc

local route: { [number]: Step } = {
	[q.conspirarkarium] = { by = n.neinheart, to = n.neinheart, start = offerAndFinish },
	[q.tripleVoltCrisis] = { by = n.vincent, to = n.vincent, finish = finishInField(ossyria.field.ariant) },
	[q.information1] = { by = n.victor, to = n.victor },
	[q.information2] = { by = n.victor, to = n.victor },
	[q.information3] = { by = n.victor, to = n.victor },
	[q.fightMissing1] = { by = n.victor, start = offerNote },
	[q.fightMissing2] = { by = n.apexSlave, to = n.apex },
	[q.terribleExperiment] = { by = n.agent, to = n.agent, start = offerAndFinish },
	[q.offer1] = { by = n.agent, to = n.agent },
	[q.offer2] = { by = n.agent, to = n.agent },
	[q.pact1] = { by = n.agent, to = n.carson, finish = finishPact1 },
	[q.pact2] = { by = n.agent, to = n.maed },
	[q.labSearch] = { by = n.agent, to = n.agent, finish = finishInField(ossyria.field.zenumistHall) },
	[q.zenumistSecret1] = { by = n.agent, to = n.ladderAgent },
	[q.zenumistSecret2] = { by = n.ladderAgent, to = n.vickyCell },
	[q.cardKey1] = { by = n.vickyCell, to = n.vickyCell },
	[q.cardKey2] = { by = n.vickyCell, to = n.vickyCell },
	[q.cardKey3] = { by = n.vickyCell, to = n.vickyCell },
	[q.theMissing1] = { by = n.cellAgent, to = n.croak, finish = finishTheMissing1 },
	[q.theMissing2] = { by = n.croak, to = n.cellAgent },
	[q.offToAlcadno] = { by = n.vickyLab, to = n.vincentLab, start = offerAlcadno },
	[q.rescue1] = { by = n.alcadnoAgent, to = n.alcadnoAgent },
	[q.rescue2] = { by = n.alcadnoAgent, to = n.alcadnoAgent, finish = finishRescue2 },
	[q.tripleVolt] = { by = n.alchemV, to = n.alchemV, finish = finishTripleVolt },
}

local order = {
	q.conspirarkarium, q.tripleVoltCrisis, q.information1, q.information2, q.information3,
	q.fightMissing1, q.fightMissing2, q.terribleExperiment, q.offer1, q.offer2, q.pact1, q.pact2,
	q.labSearch, q.zenumistSecret1, q.zenumistSecret2, q.cardKey1, q.cardKey2, q.cardKey3,
	q.theMissing1, q.theMissing2, q.offToAlcadno, q.rescue1, q.rescue2, q.tripleVolt,
}

-- The start script of a 59190-59237 quest
function ossyria.start(npc: Npc, user: User, quest: Quest)
	local step = route[quest.id]
	local handler = if step ~= nil and step.start ~= nil then step.start else offerQuest
	handler(npc, user, quest)
end

-- The end script of a 59190-59237 quest
function ossyria.finish(npc: Npc, user: User, quest: Quest)
	local step = route[quest.id]
	local handler = if step ~= nil and step.finish ~= nil then step.finish else finishQuest
	handler(npc, user, quest)
end

-- An NPC click: the first step this NPC can start or end. False when none applies
function ossyria.npcTalk(npc: Npc, user: User): boolean
	for _, id in order do
		local step = route[id]
		local quest = user:quest(id)
		local state = quest.state
		if state == ossyria.kNotStarted and step.by == npc.id and quest:canStart(npc.id) then
			ossyria.start(npc, user, quest)
			return true
		end
		if state == ossyria.kStarted and step.to == npc.id then
			if quest:canComplete(npc.id) or id == q.rescue2 then
				ossyria.finish(npc, user, quest)
			else
				local entry = steps[id]
				local pending = if entry ~= nil then entry.pending else nil
				if pending ~= nil then
					npc:sayOk(pending)
				elseif step.by ~= npc.id or not ossyria.waiting(npc, id) then
					npc:sayOk(`Come back once #b{quest.name}#k is done.`)
				end
			end
			return true
		end
		if state == ossyria.kStarted and step.by == npc.id and ossyria.waiting(npc, id) then
			return true
		end
	end
	return false
end

function ossyria.talk(npc: Npc, user: User)
	if not ossyria.npcTalk(npc, user) then
		npc:sayOk(talk.idle[npc.id] or "...")
	end
end

return ossyria
