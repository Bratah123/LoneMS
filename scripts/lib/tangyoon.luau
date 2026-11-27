--!strict
-- Cooking with Tangyoon (PQuest.img 1327, tangyoon): the fields, mobs, items, dishes, rules and lines its scripts share
local tangyoon = {}

tangyoon.event = "tangyoon"
tangyoon.pquest = 1327

tangyoon.field = {
	guestHouse = 910002000,
	kitchen = 912080000,
	cauldron = 912080100,
	perfectExit = 912080110,
	exit = 912080120,
}

tangyoon.npc = {
	entry = 1097000,
	kitchen = 1097001,
}

tangyoon.item = {
	certificate = 4033668,
	hat = 1003762,
	outfit = 1052578,
	medal = 1142589,
	gourmandPower = 2023163,
}

tangyoon.quest = {
	intro = 30100,
	approved = 30101,
	-- Check.img 30101 completes at this plain record >= 3
	perfectCount = 30102,
}

-- KMST QUEST_STATE_PERFORM
tangyoon.kQuestStarted = 1
tangyoon.perfectDishesNeeded = 3

tangyoon.mob = {
	-- 25 ingredients from here, 5 per dish in dish order (Mob.wz names, wiki dish lists)
	firstIngredient = 9300654,
	tasteburner = 9300679,
	mrChomps = 9300680,
	trashCan = 9300681,
}

tangyoon.dishCount = 5
tangyoon.roundCount = 5
tangyoon.ingredientCount = 25

-- The order the wiki lists them, which is the order of the ingredient ids
tangyoon.dishes = { "Stir-fried Pork", "Escargot", "Cold Jellyfish Salad", "Mushroom Chow Fun", "Slime Pudding" }

-- 0-based dish and 1-based round: the ingredient the dish needs that round
function tangyoon.ingredient(dish: number, round: number): number
	return tangyoon.mob.firstIngredient + 5 * dish + (round - 1)
end

tangyoon.rules = {
	-- Inven 2014 (wiki 90)
	waveSeconds = 80,
	waveTick = 5,
	wavePerSpot = 2,
	waveCap = 12,
	-- How often a cleared pot is looked for while a round waits on its last mobs
	clearPoll = 2,
	tasteburners = 5,
	-- Gauge digits are 1 character; 10 and 11 are too close to the client's own fail
	tasteMin = 3,
	tasteMax = 9,
	-- Seconds between checks for a pot empty enough to taste
	bossPoll = 2,
	exitSeconds = 180,
	-- PQuest.img 1327 levelMin / levelMax, checked for every member at entry
	levelMin = 60,
	levelMax = 90,
	-- QuestInfo 1327: Time Limit 20 min
	timeLimit = 1200,
	-- Inven 2014 (wiki 3 / 2)
	hatPrice = 5,
	outfitPrice = 3,
	perfectCertificates = 2,
	certificates = 1,
	-- A cook this many levels under the cooks' average gets this percent of the EXP (wiki)
	lowLevelGap = 20,
	lowLevelPercent = 20,
	partyPoints = 100,
	-- Inven 2014: unburned Tasteburners ruin the dish and fail the run (the wiki counts a mistake)
	tasteburnersFail = true,
}

-- The pot rim is one foothold, (196, -69) to (1538, -69); the floor is y 150
tangyoon.rimSpots = { { x = 450, y = -69 }, { x = 800, y = -69 }, { x = 1150, y = -69 } }
tangyoon.floorSpots = {
	{ x = 300, y = 150 },
	{ x = 550, y = 150 },
	{ x = 800, y = 150 },
	{ x = 1050, y = 150 },
	{ x = 1300, y = 150 },
}
tangyoon.bossSpot = { x = 800, y = -69 }

-- maplestorywiki.net: Lv 60-69 21726 * 1.06^(L - 30), Lv 70-90 220455 * 1.037^(L - 70), the Lv 90 value above
function tangyoon.expFor(level: number, average: number): number
	local capped = math.min(level, 90)
	local exp
	if capped < 70 then
		exp = 21726 * 1.06 ^ (capped - 30)
	else
		exp = 220455 * 1.037 ^ (capped - 70)
	end
	if level + tangyoon.rules.lowLevelGap <= average then
		exp = exp * tangyoon.rules.lowLevelPercent / 100
	end
	return math.floor(exp)
end

-- FloatNotice 74, AsianFood by the v176 enum (not seen in game)
tangyoon.notice = { type = 74, ms = 7000 }

tangyoon.line = {
	welcome = "Welcome to my kitchen! Help me cook the dish I have in mind, one ingredient at a time.",
	choose = "Round %d: the chooser picks ingredient %d of the %s.",
	chooser = "Round %d: choose ingredient %d of the %s! Talk to me if you closed the recipe window.",
	picked = "Into the pot it goes! Defeat the ingredients as they come.",
	clear = "That is enough! Clear the pot!",
	tasteburners = "Tasteburners! Put them out before the dish burns!",
	burned = "The Tasteburners burned the dish!",
	taste = "Now taste it! Stop the salt at the right moment.",
	tasted = "Just right! Gourmand Power fills you.",
	mrChomps = "A perfect dish! Mr. Chomps has come to taste it!",
	trashCan = "Something went wrong... the Trash Can is hungry for it!",
	cooked = "The cooking is done! Talk to me to claim your reward.",
}

return tangyoon
