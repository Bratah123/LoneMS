--!strict
-- The Beast Tamer's Ereve, Sleepywood and El Nath arc 59100-59142
local direction = require("lib/direction")
local dialog = require("lib/beast_tamer_victoria_talk")

local victoria = {}

victoria.npc = dialog.npc

victoria.kNotStarted = 0
victoria.kStarted = 1
victoria.kCompleted = 2

victoria.kSharedInstance = 0

victoria.quest = {
	skeptic = 59100,
	excavation1 = 59125,
	canary = 59126,
	excavation2 = 59127,
	minah = 59128,
	excavation3 = 59129,
	anotherDoor = 59130,
	firstDoor = 59131,
	secondDoor = 59132,
	thirdDoor = 59133,
	tristanSword = 59134,
	swordSurprise = 59135,
	beggarKing = 59136,
	oneWish = 59137,
	oneMoreWish = 59138,
	oneLastWish = 59139,
	tripleDummies = 59140,
	masterTracker = 59141,
	endOfTheLine = 59142,
}

victoria.field = {
	ereve = 130000000,
	henesys = 100000000,
	-- The Knights Chamber copies that return to Ereve, in walk order
	walk = { 866010500, 866010505, 866010506, 866010508, 866010509 },
	gloomyTemple = 105030400,
	excavationSite = 866401000,
	elNath = 211000000,
	-- The five fields that run onUserEnter_866010530, in trail order
	trail = { 866010530, 866000351, 866000600, 866000610, 866000620 },
	trailEnd = 866402000,
	conferenceRoom = 866010670,
}

victoria.item = {
	tristanSword = 2432255,
	scabbard = 4034016,
	magnifyingGlass = 2432260,
}

victoria.event = {
	trailEnd = "bt_trail_end",
}

-- The trail end copy: Leon on the top platform west of sp, a 60 s farewell
victoria.trailEndRule = {
	timeLimit = 10 * 60,
	homeSeconds = 60,
	homeTimer = "home",
	leonX = -380,
	leonY = -682,
}

local quests = victoria.quest
local fields = victoria.field
local npcs = victoria.npc
local items = victoria.item

-- QuestEx key the last walk beat writes on 59100
local kWalkKey = "walk"
local kWalkDone = "1"

local kComeBack = "Come back when you're ready."
local kRoom = "Make some room in your inventory and talk to me again."

type Line = dialog.Line
type Talk = dialog.Talk

export type Handler = (npc: Npc, user: User, quest: Quest) -> ()

local function unpackLine(line: Line): (string, number?, boolean)
	if type(line) == "string" then
		return line, nil, false
	end
	return line.text, line.speaker, line.player == true
end

-- Next on each line; OK on the last one when closeLast
function victoria.say(npc: Npc, pages: { Line }, closeLast: boolean)
	for index, line in pages do
		local text, speaker, player = unpackLine(line)
		local who = if speaker ~= nil then npc:speaker(speaker) else npc
		if closeLast and index == #pages then
			who:sayOk(text, { playerSpeaks = player })
		else
			who:sayNext(text, { playerSpeaks = player })
		end
	end
end

-- The quest window's offer as a talk: pages, accept, start, answer
function victoria.offer(npc: Npc, quest: Quest, talk: Talk?): boolean
	local side = if talk ~= nil then talk.start else nil
	if side ~= nil then
		victoria.say(npc, side.pages, false)
	end
	local accept = if side ~= nil then side.accept else `Will you take on #b{quest.name}#k?`
	if not npc:askAccept(accept) then
		npc:sayOk(if side ~= nil and side.no ~= nil then side.no else kComeBack)
		return false
	end
	if not quest:start() then
		npc:sayOk(kRoom)
		return false
	end
	if side ~= nil and side.yes ~= nil then
		victoria.say(npc, side.yes, true)
	end
	return true
end

-- The quest window's end as a talk: pages, the act, the closing lines
function victoria.complete(npc: Npc, quest: Quest, talk: Talk?): boolean
	local side = if talk ~= nil then talk.finish else nil
	if side ~= nil then
		victoria.say(npc, side.pages, side.after == nil)
	end
	if not quest:complete() then
		npc:sayOk(kRoom)
		return false
	end
	if side ~= nil and side.after ~= nil then
		victoria.say(npc, side.after, true)
	end
	return true
end

-- Gives a story item the player lacks; false when it does not fit
local function giveOnce(user: User, itemId: number): boolean
	if user:hasItem(itemId) then
		return true
	end
	if not user:canHold(itemId) then
		user:message("Make room in your inventory first.")
		return false
	end
	return user:gainItem(itemId)
end

local function startSkeptic(npc: Npc, user: User, quest: Quest)
	if victoria.offer(npc, quest, dialog.quests[quest.id]) then
		user:warp(fields.walk[1])
	end
end

local function finishSkeptic(npc: Npc, user: User, quest: Quest)
	if quest:getEx(kWalkKey) ~= kWalkDone and npc:askYesNo("We never finished our walk to the Knights Chamber. Shall we go now?") then
		user:warp(fields.walk[1])
	end
	victoria.complete(npc, quest, dialog.quests[quest.id])
end

local function finishBeggarKing(npc: Npc, user: User, quest: Quest)
	if victoria.complete(npc, quest, dialog.quests[quest.id]) then
		user:warp(fields.conferenceRoom)
	end
end

local starts: { [number]: Handler } = {
	[quests.skeptic] = startSkeptic,
}

local finishes: { [number]: Handler } = {
	[quests.skeptic] = finishSkeptic,
	[quests.beggarKing] = finishBeggarKing,
}

-- The NPCs of the arc and the steps each one starts or ends, in chain order
type Step = { quest: number, start: boolean?, finish: boolean? }

local routes: { [number]: { Step } } = {
	[npcs.dug] = {
		{ quest = quests.excavation1, start = true, finish = true },
		{ quest = quests.canary, start = true },
		{ quest = quests.anotherDoor, finish = true },
		{ quest = quests.firstDoor, start = true },
		{ quest = quests.tristanSword, finish = true },
		{ quest = quests.swordSurprise, start = true, finish = true },
	},
	[npcs.canary] = {
		{ quest = quests.canary, finish = true },
		{ quest = quests.excavation2, start = true, finish = true },
		{ quest = quests.minah, start = true },
		{ quest = quests.firstDoor, finish = true },
		{ quest = quests.secondDoor, start = true },
	},
	[npcs.minah] = {
		{ quest = quests.minah, finish = true },
		{ quest = quests.excavation3, start = true, finish = true },
		{ quest = quests.anotherDoor, start = true },
		{ quest = quests.secondDoor, finish = true },
		{ quest = quests.thirdDoor, start = true },
		{ quest = quests.tripleDummies, finish = true },
		{ quest = quests.masterTracker, start = true },
	},
	[npcs.mudry] = {
		{ quest = quests.thirdDoor, finish = true },
		{ quest = quests.tristanSword, start = true },
	},
	[npcs.leon] = {
		{ quest = quests.oneWish, start = true, finish = true },
		{ quest = quests.oneMoreWish, start = true, finish = true },
		{ quest = quests.oneLastWish, start = true, finish = true },
		{ quest = quests.tripleDummies, start = true },
		{ quest = quests.masterTracker, finish = true },
		{ quest = quests.endOfTheLine, start = true },
	},
}

-- q59100s-q59140s: the step's start talk
function victoria.start(npc: Npc, user: User, quest: Quest)
	if quest.state ~= victoria.kNotStarted then
		return
	end
	local handler = starts[quest.id]
	if handler ~= nil then
		handler(npc, user, quest)
	else
		victoria.offer(npc, quest, dialog.quests[quest.id])
	end
end

-- After an end, the same NPC offers the next step it starts
local function offerNext(npc: Npc, user: User, questId: number)
	local steps = routes[npc.id]
	if steps == nil or user:questState(questId) ~= victoria.kCompleted then
		return
	end
	for index, step in steps do
		if step.quest == questId then
			local following = steps[index + 1]
			if following ~= nil and following.start == true then
				local upcoming = user:quest(following.quest)
				if upcoming.state == victoria.kNotStarted and upcoming:canStart(npc.id) then
					victoria.start(npc, user, upcoming)
				end
			end
			return
		end
	end
end

-- q59100e-q59136e: the step's end talk, then the NPC's next offer
function victoria.finish(npc: Npc, user: User, quest: Quest)
	if quest.state ~= victoria.kStarted then
		return
	end
	local handler = finishes[quest.id]
	if handler ~= nil then
		handler(npc, user, quest)
	else
		victoria.complete(npc, quest, dialog.quests[quest.id])
	end
	offerNext(npc, user, quest.id)
end

-- A started step's own branch at its NPC, true when it talked
local function startedTalk(npc: Npc, user: User, quest: Quest): boolean
	local glassStep = (quest.id == quests.masterTracker and npc.id == npcs.minah) or (quest.id == quests.endOfTheLine and npc.id == npcs.leon)
	if glassStep and not user:hasItem(items.magnifyingGlass) then
		if giveOnce(user, items.magnifyingGlass) then
			npc:sayOk("Lost the magnifying glass already? Lucky for you, there's a spare. Don't lose this one!")
		else
			npc:sayOk(kRoom)
		end
		return true
	end
	return false
end

-- The arc's step at this NPC. False when none applies
function victoria.npcTalk(npc: Npc, user: User): boolean
	local steps = routes[npc.id]
	if steps == nil then
		return false
	end
	for _, step in steps do
		local quest = user:quest(step.quest)
		local state = quest.state
		if state == victoria.kNotStarted and step.start == true and quest:canStart(npc.id) then
			victoria.start(npc, user, quest)
			return true
		end
		if state == victoria.kStarted then
			if step.finish == true and quest:canComplete(npc.id) then
				victoria.finish(npc, user, quest)
				return true
			end
			if startedTalk(npc, user, quest) then
				return true
			end
			local talk = dialog.quests[step.quest]
			if talk ~= nil and talk.waiting ~= nil then
				npc:sayOk(talk.waiting)
				return true
			end
		end
	end
	return false
end

-- onUserEnter_8660105xx: one beat of the 59100 walk, then the next field
function victoria.walk(user: User, fieldId: number)
	local skeptic = user:quest(quests.skeptic)
	local beat = dialog.walk[fieldId]
	local index = table.find(fields.walk, fieldId)
	if skeptic.state ~= victoria.kStarted or beat == nil or index == nil then
		user:warp(fields.ereve)
	else
		direction.begin(user, { lock = false })
		direction.talk(user, beat)
		direction.finish(user)
		local nextField = fields.walk[index + 1]
		if nextField ~= nil then
			user:warp(nextField)
		else
			skeptic:setEx(kWalkKey, kWalkDone)
			user:warp(fields.ereve)
		end
	end
end

-- The Kerning Square and El Nath scene copies of the expired arcs, and where each leaves to
local expiredScenes: { [number]: number } = {
	[866010501] = fields.ereve,
	[866010502] = fields.henesys,
	[866010503] = fields.henesys,
	[866010504] = fields.henesys,
	[866010507] = fields.elNath,
}

-- onUserEnter of a scene no live quest plays: straight out
function victoria.expiredScene(user: User, fieldId: number)
	user:warp(expiredScenes[fieldId] or fields.ereve)
end

-- 59134 open, or the sword lost before 59135 is done
local function needsSword(user: User): boolean
	if user:hasItem(items.tristanSword) then
		return false
	end
	local found = user:questState(quests.tristanSword)
	return found == victoria.kStarted or (found == victoria.kCompleted and user:questState(quests.swordSurprise) ~= victoria.kCompleted)
end

-- enterTristanBT, the third door of the Gloomy Temple
function victoria.enterExcavation(user: User)
	if not needsSword(user) then
		user:message("The heavy door behind Mudry will not budge.")
		return
	end
	user:warp(fields.excavationSite)
end

-- outTristanBT
function victoria.leaveExcavation(user: User)
	user:warp(fields.gloomyTemple, "in00")
end

-- onUserEnter_866401000: Triple Volt's ambush, then the sword
function victoria.excavationSite(user: User)
	if not needsSword(user) then
		return
	end
	if user:questState(quests.tristanSword) == victoria.kStarted then
		direction.begin(user, { lock = false })
		direction.talk(user, dialog.excavation)
		direction.finish(user)
	end
	if giveOnce(user, items.tristanSword) then
		user:message("You got Tristan's Sword. Take it to Dug.")
	end
end

-- Tristan's Treasure (9390425): the sword again for a player who lacks it
function victoria.tristanTreasure(npc: Npc, user: User)
	if not needsSword(user) then
		npc:sayOk("(An empty stone pedestal. Whatever rested here is gone.)", { playerSpeaks = true })
		return
	end
	if giveOnce(user, items.tristanSword) then
		npc:sayOk("(Tristan's Sword lies on the pedestal. You take it.)", { playerSpeaks = true })
	else
		npc:sayOk("(Tristan's Sword lies on the pedestal, but you have no room to carry it.)", { playerSpeaks = true })
	end
end

-- consume_2432255: 59135, the empty scabbard comes loose
function victoria.useSword(npc: Npc, user: User)
	local opts = { playerSpeaks = true }
	if user:questState(quests.swordSurprise) ~= victoria.kStarted then
		npc:sayOk("(The sword hums faintly in its scabbard. It does not want to be drawn.)", opts)
		return
	end
	if user:hasItem(items.scabbard) then
		npc:sayOk("(You already pulled the scabbard loose. Show it to Dug.)", opts)
		return
	end
	if not user:canHold(items.scabbard) then
		npc:sayOk("(Make room in your Etc inventory first.)", opts)
		return
	end
	npc:sayNext("(You grip the hilt and pull with all your strength...)", opts)
	npc:sayNext("(The blade won't come free, but the scabbard slips loose in your hand. It is strangely light.)", opts)
	if user:gainItem(items.scabbard) then
		npc:sayOk("(You got #b#t4034016##k. The sword seals itself again. Show the scabbard to Dug.)", opts)
	end
end

-- onUserEnter_866010670: the conference after 59136, back to Ereve
function victoria.conferenceRoom(user: User)
	if user:questState(quests.beggarKing) == victoria.kCompleted and user:questState(quests.oneWish) == victoria.kNotStarted then
		direction.begin(user, { lock = false })
		direction.talk(user, dialog.conference)
		direction.finish(user)
	end
	user:warp(fields.ereve)
end

-- onUserEnter_866010530, shared by the five trail fields: the next print
function victoria.trailStep(user: User, fieldId: number)
	local index = table.find(fields.trail, fieldId)
	if index == nil or user:questState(quests.endOfTheLine) ~= victoria.kStarted then
		return
	end
	direction.begin(user, { lock = false })
	direction.talk(user, dialog.trailHint(index))
	direction.finish(user)
end

-- consume_2432260: 59142, one hop along the trail per use
function victoria.useGlass(npc: Npc, user: User)
	local opts = { playerSpeaks = true }
	if user:questState(quests.endOfTheLine) ~= victoria.kStarted then
		npc:sayOk("(Minah's magnifying glass. Everything looks very big through it.)", opts)
		return
	end
	local fieldId = user.fieldId
	local index = table.find(fields.trail, fieldId)
	if fieldId == fields.elNath then
		npc:sayNext("(Through the glass, faint footprints appear in the snow, heading out of town...)", opts)
		user:warp(fields.trail[1])
	elseif index == nil then
		npc:sayOk("(Nothing but snow. Nonvon Leon said to start looking near El Nath.)", opts)
	elseif index < #fields.trail then
		npc:sayNext("(You pick up the footprints again...)", opts)
		user:warp(fields.trail[index + 1])
	else
		npc:sayNext("(The footprints end at the gorge. Someone is waiting there...)", opts)
		user:createInstance(victoria.event.trailEnd, fields.trailEnd)
	end
end

-- onUserEnter_866402000: 59142 ends here, then Leon talks
function victoria.trailEnd(user: User)
	local line = user:quest(quests.endOfTheLine)
	if line.state ~= victoria.kStarted then
		return
	end
	if user.instanceId == victoria.kSharedInstance then
		user:createInstance(victoria.event.trailEnd, fields.trailEnd)
	end
	if not line:forceComplete(npcs.leonFound) then
		user:message("The footprints end here, but nobody is around.")
		return
	end
	direction.begin(user, { lock = false })
	direction.talk(user, dialog.trailEnd)
	direction.finish(user)
end

-- bt_trail_end onEnter: Leon once, and the farewell timer once 59142 is done
function victoria.trailEndEntered(instance: Instance, user: User, fieldId: number)
	if fieldId ~= fields.trailEnd then
		return
	end
	local rule = victoria.trailEndRule
	local state = instance.state
	if state.spawned ~= true then
		state.spawned = true
		user.field:spawnNpc(npcs.leonFound, rule.leonX, rule.leonY, { flip = true })
	end
	if state.farewell ~= true and user:questState(quests.endOfTheLine) == victoria.kCompleted then
		state.farewell = true
		instance:setTimer(rule.homeTimer, rule.homeSeconds)
	end
end

function victoria.trailEndTimer(instance: Instance, name: string)
	if name == victoria.trailEndRule.homeTimer then
		instance:warpAll(fields.elNath)
	end
end

return victoria
