--!strict
-- Mori Ranmaru: the Dead Mine story talks, the two Secret Altar Paths and the fight in the Secret Altar
local boss = require("lib/boss")
local questTalk = require("lib/quest_talk")

local ranmaru = {}

ranmaru.npc = {
	sakuno = 9130021,
	tokugawa = 9130087,
	door = 9130088,
	hardDoor = 9130089,
	ranmaru = 9130090,
	madman = 9130091,
}

ranmaru.quest = {
	sakunoBeckons = 57479,
	stopRanmaru = 57480,
}

-- The second quest of each job group's pair: Hayato, Kanna, everyone else
local STOP_RANMARU_QUESTS = { 57476, 57478, 57480 }

local kNotStarted = 0

local DEAD_MINE = 211041700
local NORMAL_PATH = 807300100
local NORMAL_ROOM = 807300110
local NORMAL_RETURN_PATH = 807300120
local HARD_PATH = 807300200
local HARD_ROOM = 807300210
local HARD_RETURN_PATH = 807300220

local SUMMON_X = -373
local GROUND_Y = 123

local SUMMON_TEXT = "So Tokugawa's hounds have sniffed out my altar. The ritual is all but complete, and Lord Nobunaga's will shall be done.\r\nStep forward if you wish to die for nothing."
local NOT_LEADER_SUMMON_TEXT = "I will not waste my breath on a follower. Send your leader."
local IDLE_TEXT = "Mori Ranmaru is hiding somewhere in these mines. I will find his altar."

ranmaru.mode = {
	normal = {
		key = "normal",
		label = "Mori Ranmaru",
		menuChoice = "The Secret Altar Path (Normal Mode, Lv. %d+)",
		event = "ranmaru_normal",
		difficulty = 1,
		group = "ranmaru_normal",
		fields = { NORMAL_ROOM, NORMAL_RETURN_PATH },
		room = NORMAL_ROOM,
		entrance = NORMAL_PATH,
		entranceNpc = ranmaru.npc.door,
		returnField = NORMAL_PATH,
		encounter = {
			startNpc = ranmaru.npc.ranmaru,
			firstBody = 9421581,
			lastBody = 9421581,
			summonReactor = 8079000,
			summon1 = 9421575,
			summon1X = -701,
			summon1Y = -169,
			summon2 = 9421576,
			summon2X = -69,
			summon2Y = -135,
		},
	} :: boss.Mode,
	hard = {
		key = "hard",
		label = "Madman Ranmaru",
		menuChoice = "The Secret Altar Path (Hard Mode, Lv. %d+)",
		event = "ranmaru_hard",
		difficulty = 2,
		group = "ranmaru_hard",
		fields = { HARD_ROOM, HARD_RETURN_PATH },
		room = HARD_ROOM,
		entrance = HARD_PATH,
		entranceNpc = ranmaru.npc.hardDoor,
		returnField = HARD_PATH,
		encounter = {
			startNpc = ranmaru.npc.madman,
			firstBody = 9421583,
			lastBody = 9421589,
			summonReactor = 8079001,
			summon1 = 9421577,
			summon1X = -701,
			summon1Y = -169,
			summon2 = 9421578,
			summon2X = -69,
			summon2Y = -135,
			summon3 = 9421579,
			summon3X = -333,
			summon3Y = -298,
			fireSummon = 9421579,
			fireReactor = 8079002,
			firePillar = 9421585,
			fireFirstX = 600,
			fireLastX = -1040,
			fireStep = 80,
			fireY = GROUND_Y,
		},
	} :: boss.Mode,
}

local modes: { boss.Mode } = { ranmaru.mode.normal, ranmaru.mode.hard }
ranmaru.modes = modes

ranmaru.boss = boss.define({
	group = "ranmaru",
	modes = modes,
	pickMode = "entrance",
	text = {
		notLeader = "Only the leader of a party may open the way to the Secret Altar. Form a party, and have its leader come to me.",
		noMode = "The Secret Altar cannot be reached from here.",
		confirm = function(mode: boss.Mode): string
			return `Will your party face #b{mode.label}#k at the Secret Altar? Your whole party will come along, and you will have 60 minutes.`
		end,
		leave = "Do you want to leave the Secret Altar? Your entry will not be given back.",
		stay = "Then go back, and stop the ritual.",
	},
	exit = "forcedReturn",
	fightSeconds = 60 * 60,
	afterClear = "loot",
	lootSeconds = 180,
	showClock = true,
	strictPortals = true,
	startOn = "script",
	encounter = {
		summonX = SUMMON_X,
		summonY = GROUND_Y,
	},
})

local function ask(pages: { questTalk.Page }, question: string, accepted: string, declined: string): questTalk.Offer
	return { lines = pages, question = question, after = { accepted }, decline = declined }
end

local voice: questTalk.Voice = {
	paging = "prev",
	atNpc = true,
	notNow = "This is not the time for that yet.",
	makeRoom = "Make some room in your inventory first.",
}

local talk: { [number]: questTalk.Lines } = {
	[ranmaru.quest.sakunoBeckons] = {
		start = ask({
			"I've been waiting for you.",
			`#b#p{ranmaru.npc.tokugawa}##k thinks he knows what #b#p{ranmaru.npc.ranmaru}##k, the Oda Army's head Onmyouji, is up to. He is waiting at #b#m{DEAD_MINE}##k in the El Nath Mountains.`,
		}, "Will you meet him there?", `Go to #b#m{DEAD_MINE}##k in the El Nath Mountains and report to #b#p{ranmaru.npc.tokugawa}##k to learn the details.`, "Please think about it. Ranmaru is dangerous."),
		finish = {
			lines = { `You came. #b#p{ranmaru.npc.ranmaru}##k has been hiding here, in the mines below El Nath.` },
		},
	},
	[ranmaru.quest.stopRanmaru] = {
		start = ask({
			`#b#p{ranmaru.npc.ranmaru}##k has built a secret altar deep in #m{DEAD_MINE}#. I do not know what ritual he is preparing, but it cannot be anything good.`,
		}, `It's time someone taught #b#p{ranmaru.npc.ranmaru}##k a lesson. Will you go?`, "I can show you the way to his altar. Talk to me when you are ready.", "Think it over. I will wait here."),
	},
}

local handlers = questTalk.handlers(talk, voice)

-- q57479s and q57480s
ranmaru.start = handlers.start

local function acceptedStopRanmaru(user: User): boolean
	for _, id in STOP_RANMARU_QUESTS do
		if user:quest(id).state ~= kNotStarted then
			return true
		end
	end
	return false
end

local function pathChoice(user: User, mode: boss.Mode): string
	local group = mode.group :: string
	local line = string.format(mode.menuChoice :: string, bossGradeMinLevel(group, mode.difficulty :: number))
	return `#b{line}#k ({boss.entriesText(user, group)})`
end

-- Tokugawa Ieyasu (9130087), Dead Mine III: 57479 and 57480, then the way to a Secret Altar Path
function ranmaru.talkTokugawa(npc: Npc, user: User)
	if user.fieldId ~= DEAD_MINE then
		log(`{user.name} talked to Tokugawa Ieyasu outside Dead Mine III, in field {user.fieldId}`)
		return
	end
	if questTalk.runSteps(npc, user, {
		{ quest = ranmaru.quest.sakunoBeckons, finish = handlers.finish },
		{ quest = ranmaru.quest.stopRanmaru, start = handlers.start },
	}) then
		return
	end
	if not acceptedStopRanmaru(user) then
		npc:sayOk(IDLE_TEXT)
		return
	end
	local choices = {}
	for _, mode in modes do
		table.insert(choices, pathChoice(user, mode))
	end
	local mode = modes[npc:askMenu(`I have found the way to #b#p{ranmaru.npc.ranmaru}##k's altar. Which path will you take?`, choices) + 1]
	if mode == nil then
		return
	end
	local minLevel = bossGradeMinLevel(mode.group :: string, mode.difficulty :: number)
	if user.level < minLevel then
		npc:sayOk(`That path would be your grave. Come back when you are at least Lv. {minLevel}.`)
		return
	end
	user:warp(mode.entrance :: number)
end

-- The door NPCs (9130088, 9130089): enter from a Secret Altar Path, leave from a Secret Altar
function ranmaru.talkDoor(npc: Npc, user: User)
	local inside = ranmaru.boss:modeByField(user.fieldId)
	if inside ~= nil then
		if user.fieldId ~= inside.room then
			log(`{user.name} talked to a Secret Altar door in field {user.fieldId}, which has none`)
			return
		end
		ranmaru.boss:leave(npc, user)
		return
	end
	if user.fieldId ~= NORMAL_PATH and user.fieldId ~= HARD_PATH then
		log(`{user.name} talked to a Secret Altar door outside the Ranmaru fields, in field {user.fieldId}`)
		return
	end
	ranmaru.boss:acceptParty(npc, user)
end

-- The RanmaruEnter(2) and Ranmaruout(2) portals open the field's door NPC
function ranmaru.portalNpc(user: User)
	local inside = ranmaru.boss:modeByField(user.fieldId)
	if inside ~= nil and user.fieldId == inside.room then
		user:openNpc(inside.entranceNpc :: number)
	end
	for _, mode in modes do
		if mode.entrance == user.fieldId then
			user:openNpc(mode.entranceNpc :: number)
		end
	end
	log(`{user.name} used a Secret Altar door portal in field {user.fieldId}, which has no door`)
end

-- Mori Ranmaru (9130090, 9130091) in a Secret Altar: the party leader starts the fight
function ranmaru.talkRanmaru(npc: Npc, user: User)
	local mode = ranmaru.boss:modeByField(user.fieldId)
	if mode == nil or user.fieldId ~= mode.room then
		log(`{user.name} talked to Mori Ranmaru outside a Secret Altar, in field {user.fieldId}`)
		return
	end
	if not user.partyLeader then
		npc:sayOk(NOT_LEADER_SUMMON_TEXT)
		return
	end
	if npc:askAccept(SUMMON_TEXT) then
		ranmaru.boss:signal(user, "summon")
	end
end

return ranmaru
