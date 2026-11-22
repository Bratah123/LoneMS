--!strict
-- The Tower of Oz intro: the scene maps 992000010-992000090 and quests 42009 / 42010
-- The images are Effect.wz Direction16, the voice Sound.wz Voice.img aquaris/Alicia_Soul.
-- No scene text exists in the data: the lines are written to the images and the voice line counts
local direction = require("lib/direction")
local theSeed = require("lib/the_seed")

local intro = {}

intro.firstScene = 992000010
intro.npc = {
	neinheart = 1101002,
	alicia = 2540000,
}
-- QuestEx 42003 key scene: "1" once the scenes played to the end
intro.sceneQuest = 42003
intro.sceneKey = "scene"
intro.kScenePlayed = "1"
-- Quest.wz Check.img 42009 start lvmin
intro.kRequestLevel = 100

local effectPath = "Effect/Direction16.img/effect/"
local voicePath = "Voice.img/aquaris/Alicia_Soul/"

type Scene = {
	effects: { string },
	voice: string?,
	lines: { string },
	nextField: number?,
}

-- Each map's images, its voice group (one sound per line) and the map after it; nil ends in the lobby
local scenes: { [number]: Scene } = {
	[992000010] = {
		effects = {},
		voice = "Scene1",
		lines = {
			"Welcome, traveler. I am what remains of Alicia, Transcendent of Life.",
			"Let me show you why this tower sleeps beneath the sea.",
		},
		nextField = 992000020,
	},
	[992000020] = {
		effects = { "terrorOfBlack0/0", "terrorOfBlack1/0" },
		voice = "Scene2",
		lines = {
			"Long ago, the Black Mage's darkness swept across Maple World.",
			"Forests withered, and every living thing trembled before him.",
			"I feared nothing would be left once he was done.",
		},
		nextField = 992000030,
	},
	[992000030] = {
		effects = { "sealBlack0/0", "sealBlack1/0" },
		voice = "Scene3",
		lines = {
			"Heroes rose against him and sealed him away.",
			"But a seal is not an ending. I knew he would return one day.",
			"If he won, the gift of life the World Tree gave us would vanish too.",
			"So I made a plan of my own.",
		},
		nextField = 992000040,
	},
	[992000040] = {
		effects = {},
		voice = "Scene4",
		lines = {
			"Life has to go on, whatever becomes of us.",
			"I needed a place he would never think to look,",
			"deep below the waves, beyond the reach of his darkness,",
			"and guardians to keep it safe.",
		},
		nextField = 992000050,
	},
	[992000050] = {
		effects = { "createTower0/0", "createTower1/0", "createTower2/0" },
		voice = "Scene5",
		lines = {
			"So I raised the Tower of Oz from the bottom of the sea,",
			"and hid the seeds of life at its very top.",
		},
		nextField = 992000060,
	},
	[992000060] = {
		effects = { "dTower/0" },
		voice = "Scene6",
		lines = {
			"Fifty floors of trials stand between the seeds and anyone who would take them.",
			"Only the strong and the clever may climb.",
			"Even after my body was gone, my soul stayed to watch over it.",
		},
		nextField = 992000070,
	},
	[992000070] = {
		effects = { "ozFamily/0" },
		voice = "Scene7",
		lines = {
			"I gave the tower its guardians: the Giant Spider, the Tin Woodman, the Cowardly Lion and the Scarecrow.",
			"And at the very top waits Dorothy.",
			"They test every climber without mercy. That is what I made them for.",
		},
		nextField = 992000080,
	},
	[992000080] = {
		effects = { "aquarisTowerEd/0" },
		voice = "Ed",
		lines = {
			"But the tower is waking, and something inside it has gone wrong.",
			"I need someone dumb enough... I mean brave enough to climb it.",
			"Will you be that someone?",
		},
		nextField = 992000090,
	},
	[992000090] = {
		effects = { "pushEvilEye" },
		voice = nil,
		lines = {
			"...Something stirs in the depths below the tower.",
			"Come back to the lobby. I will tell you the rest there.",
		},
		nextField = nil,
	},
}

local kFadeMs = 800
local kBlackAlpha = 255

-- Alicia's dialog, since the monologue window blacks out the art
local function narrate(user: User, scene: Scene)
	local alicia = user:speaker(intro.npc.alicia)
	local options = { noEsc = true }
	user:setDirectionMode(false)
	for index, text in scene.lines do
		if scene.voice ~= nil then
			user:fieldSound(`{voicePath}{scene.voice}/{index - 1}`)
		end
		if index < #scene.lines then
			alicia:sayNext(text, options)
		else
			alicia:sayOk(text, options)
		end
	end
	user:setDirectionMode(true)
end

-- enter_9920000X0: the map's images and lines, then the next map or the lobby
function intro.playScene(user: User)
	local scene = scenes[user.fieldId]
	if scene == nil then
		user:warp(theSeed.field.lobby)
	end
	direction.begin(user, { lock = false, blackFrame = true })
	user:setDirectionMode(true)
	user:forcedInput("none")
	for _, effect in scene.effects do
		user:screenAutoLetterBox(effectPath .. effect)
	end
	user:delay(kFadeMs)
	narrate(user, scene)
	user:blind(true, kBlackAlpha, 0, 0, 0, kFadeMs)
	user:delay(kFadeMs)
	direction.finish(user)
	if scene.nextField == nil then
		user:quest(intro.sceneQuest):setEx(intro.sceneKey, intro.kScenePlayed)
		user:warp(theSeed.field.lobby)
	end
	user:warp(scene.nextField :: number)
end

function intro.hasPlayed(user: User): boolean
	return user:questEx(intro.sceneQuest, intro.sceneKey) == intro.kScenePlayed
end

-- Alicia's Soul's "Show me the story again."
function intro.replay(user: User)
	user:warp(intro.firstScene)
end

-- enterLobby: 42009 starts if skipped and ends on arrival; a first visit plays the scenes, their return opens Alicia for 42010
function intro.onLobby(user: User)
	local towerUnderTheSea = user:quest(theSeed.quest.towerUnderTheSea)
	if towerUnderTheSea.state == theSeed.kQuestNotStarted and user.level >= intro.kRequestLevel then
		towerUnderTheSea:forceStart(intro.npc.neinheart)
	end
	if towerUnderTheSea.state == theSeed.kQuestStarted then
		towerUnderTheSea:forceComplete(intro.npc.alicia)
	end
	if user:questState(theSeed.quest.towerUnderTheSea) ~= theSeed.kQuestCompleted then
		return
	end
	if user:questState(theSeed.quest.intoTheTower) ~= theSeed.kQuestNotStarted then
		return
	end
	if not intro.hasPlayed(user) then
		user:warp(intro.firstScene)
	end
	user:openNpc(intro.npc.alicia)
end

-- q42009s: Neinheart's request from level 100
function intro.startTowerUnderTheSea(npc: Npc, user: User, quest: Quest)
	npc:sayNext("#h0#, I have an urgent request. Please hear me out.")
	npc:sayNext(
		"Alicia's Soul, the last trace of the Transcendent of Life, was found in a strange tower in the northern seas of Maple World."
	)
	npc:sayNext(
		"They say Alicia built it long ago and kept the seeds of life inside, in case the Black Mage won and destroyed everything."
	)
	if not npc:askYesNo("Will you explore the tower for us?") then
		npc:sayOk("I understand. Come back when you are ready.")
		return
	end
	if not quest:forceStart(intro.npc.neinheart) then
		return
	end
	npc:sayOk(
		"Thank you. Open the #bDimensional Mirror#k and choose the #bTower of Oz#k. Alicia's Soul waits in the tower's lobby."
	)
end

local function giveHotline(npc: Npc, user: User): boolean
	if user:hasItem(theSeed.item.hotline) then
		return true
	end
	if not user:canHold(theSeed.item.hotline) then
		npc:sayOk("Make room in your Use inventory first.")
		return false
	end
	return user:gainItem(theSeed.item.hotline)
end

-- q42010s: Alicia's Soul offers to explain the tower
function intro.startIntoTheTower(npc: Npc, user: User, quest: Quest)
	npc:sayNext("So you saw it all. Now you know why this tower exists.")
	if not quest:forceStart(intro.npc.alicia) then
		return
	end
	npc:sayOk("Talk to me again and I'll tell you how the climb works. Don't make that face, it's important!")
end

-- q42010e: the rules of the climb and the Clever Lady Hotline
function intro.finishIntoTheTower(npc: Npc, user: User, quest: Quest)
	npc:sayNext(
		"Listen closely. Inside the tower your #bStupid Timer#k runs. When it hits zero, the tower throws you out."
	)
	npc:sayNext(
		"Every fifth floor lets you rest, and every tenth floor a guardian waits. You can climb only so many floors a day."
	)
	npc:sayNext("Set #bStupid Pills#k in your slots here in the lobby, and your next climb starts with more time.")
	npc:sayNext(
		"And take this #bClever Lady Hotline#k. Use it in the tower to call me, to hear about a floor or to leave. If you lose it, I'll give you another one."
	)
	if not giveHotline(npc, user) then
		return
	end
	if quest:forceComplete(intro.npc.alicia) then
		npc:sayOk("That's everything. Now go on up, and try not to embarrass me!")
	end
end

-- Alicia's Soul's row for a lost Clever Lady Hotline
function intro.replaceHotline(npc: Npc, user: User)
	if user:questState(theSeed.quest.intoTheTower) ~= theSeed.kQuestCompleted then
		npc:sayOk("Let me explain the tower to you first.")
		return
	end
	if user:hasItem(theSeed.item.hotline) then
		npc:sayOk("You still have your Clever Lady Hotline.")
		return
	end
	if giveHotline(npc, user) then
		npc:sayOk("Here's a new Clever Lady Hotline. Try not to lose this one!")
	end
end

-- Alicia's Soul before her menu: the 42010 start or end, true when it ran
function intro.aliciaQuest(npc: Npc, user: User): boolean
	if user:questState(theSeed.quest.towerUnderTheSea) ~= theSeed.kQuestCompleted then
		return false
	end
	local quest = user:quest(theSeed.quest.intoTheTower)
	if quest.state == theSeed.kQuestNotStarted then
		intro.startIntoTheTower(npc, user, quest)
		return true
	end
	if quest.state == theSeed.kQuestStarted then
		intro.finishIntoTheTower(npc, user, quest)
		return true
	end
	return false
end

return intro
