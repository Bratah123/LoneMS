--!strict
-- The Beast Tamer story from Arboren to Henesys (59000-59065) is skipped: the Maple Administrator sends the player on
local beastTamer = require("lib/beast_tamer")
local medal = require("lib/beast_tamer_medal")

local skip = {}

-- Npc.wz 9010000 Maple Administrator
local kMapleAdministrator = 9010000
-- Cat Mode's unlock level, so every mode the skip teaches is in reach
local kSkipLevel = 50
-- QuestEx 59000 skip = 0: the player chose to play the tutorial, so the offer is not repeated
local kChoiceQuest = 59000
local kChoiceKey = "skip"
local kChoiceDeclined = "0"

-- The tutorial, Stump Town, the voyage and the Hawk / Cat unlocks 59030 / 59031
local skippedQuests = {
	59000, 59001, 59002, 59003, 59004, 59005, 59006, 59007, 59008, 59009, 59011, 59013, 59015, 59016,
	59017, 59018, 59019, 59020, 59030, 59031, 59036, 59037, 59038, 59039, 59040, 59041, 59042, 59043,
	59044, 59045, 59046, 59047, 59048, 59049, 59050, 59051, 59052, 59054, 59055, 59056, 59061, 59063,
	59064, 59065,
}

-- Never started: a started startNavi quest leaves the client's arrow on
local function completeStory(user: User)
	for _, id in skippedQuests do
		user:quest(id):completeWithoutAct()
	end
end

local mode = beastTamer.mode
local attack = beastTamer.modeAttack
local modes = {
	{ skill = mode.bear, attack = attack.bear },
	{ skill = mode.snowLeopard, attack = attack.snowLeopard },
	{ skill = mode.hawk, attack = attack.hawk },
	{ skill = mode.cat, attack = attack.cat },
}

-- Each medal auto starts its quest 59326-59328, as the story's grants do
local medals = {
	{ item = beastTamer.medal.sproutGuardian, quest = beastTamer.quest.unlockingTheBeast },
	{ item = beastTamer.medal.treeFairy, quest = beastTamer.quest.tamingTheBeast },
	{ item = beastTamer.medal.forestProtector, quest = beastTamer.quest.unleashingTheBeast },
}

-- What the story and the unlock quests leave: all four modes, their Ctrl attacks and three medals
local function grantStory(user: User)
	for _, unlock in modes do
		beastTamer.teachMode(user, unlock.skill)
		beastTamer.teachModeAttack(user, unlock.attack)
	end
	for _, award in medals do
		medal.give(user, award.item, award.quest)
	end
end

local function reachSkipLevel(user: User)
	local missing = user:expToLevel(kSkipLevel)
	if missing > 0 then
		user:gainExp(missing, false)
	end
end

-- Offers the skip once. On yes the user is warped to Henesys; on no the tutorial goes on
function skip.toHenesys(user: User)
	if not beastTamer.isBeastTamer(user) or user:questState(beastTamer.quest.toHenesys) == beastTamer.kCompleted then
		return
	end
	if user:questEx(kChoiceQuest, kChoiceKey) == kChoiceDeclined then
		return
	end
	local admin = user:speaker(kMapleAdministrator)
	local options = { noEsc = true }
	admin:sayNext("Welcome to Maple World, Beast Tamer! I'm the #bMaple Administrator#k.", options)
	if not admin:askYesNo("The Beast Tamer story in #bArboren#k is not fully implemented on this server yet. Would you like to #bskip the tutorial questline#k?\r\n\r\nYou'd start in #bHenesys#k at #blevel 50#k, with the story quests completed and all four animal modes, #bBear#k, #bSnow Leopard#k, #bHawk#k and #bCat#k, unlocked.", options) then
		user:quest(kChoiceQuest):setEx(kChoiceKey, kChoiceDeclined)
		admin:sayOk("Then enjoy the story! It won't be offered again.", options)
		return
	end
	admin:sayOk("All set. Good luck in #bHenesys#k, hero!", options)
	completeStory(user)
	grantStory(user)
	reachSkipLevel(user)
	user:warp(beastTamer.field.henesys)
end

return skip
