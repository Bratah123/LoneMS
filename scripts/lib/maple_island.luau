--!strict
-- Explorer Maple Island (Quest.wz 32200-32216, Map.wz 4000000-4000033)
local island = {}

island.kNotStarted = 0
island.kStarted = 1
island.kCompleted = 2
-- The level Quest.wz 1401-1405, the Lith Harbor instructor quests, ask for
island.kJobAdvancementLevel = 10

island.quest = {
	birth = 32200,
	headIntoLight = 32201,
	mapleTree = 32202,
	newExplorer = 32203,
	startAndComplete = 32204,
	hunting = 32205,
	consumables = 32206,
	skills = 32207,
	jump = 32208,
	equip = 32209,
	townChief = 32210,
	scram = 32211,
	notQuiteAdventure = 32212,
	flustered = 32213,
	readyToSail = 32214,
	strangeExplorer = 32215,
	victoriaOrBust = 32216,
	-- Quest.wz 1401-1405 read this record (infoNumber 1406): 1 to 5
	jobChoice = 1406,
}

island.field = {
	darkness = 4000000,
	rayOfLight = 4000001,
	aboveMapleTree = 4000010,
	mapleTreeHill = 4000011,
	snailPark = 4000012,
	smallForest = 4000013,
	dangerousForest = 4000014,
	amherst = 4000020,
	trainingCenterEntrance = 4000021,
	trainingCenters = { 4000022, 4000023, 4000024, 4000025 },
	southperry = 4000030,
	port = 4000031,
	sangriLa = 4000032,
	captainsCabin = 4000033,
	lithHarbor = 104000000,
}

island.npc = {
	rayOfLight = 10310,
	maiSnailPark = 10301,
	maiSmallForest = 10302,
	maiDangerousForest = 10303,
	lucas = 10304,
	vasily = 10305,
	sugar = 10306,
	tess = 10307,
	maiTraining = 12100,
}

-- Starts a script-only quest once. True when it is (now) started
function island.begin(user: User, questId: number): boolean
	local quest = user:quest(questId)
	if quest.state == island.kNotStarted then
		return quest:forceStart()
	end
	return quest.state == island.kStarted
end

-- Completes a script-only quest that is started. True when it is complete
function island.finish(user: User, questId: number): boolean
	local quest = user:quest(questId)
	if quest.state == island.kStarted then
		return quest:forceComplete()
	end
	return quest.state == island.kCompleted
end

-- Ends 32216 once the job choice is in QR 1406 and lands the ship at Lith Harbor
function island.sail(user: User)
	user:quest(island.quest.victoriaOrBust):complete()
	-- The island's quest EXP ends below that level, so the ship gives the rest
	user:gainExp(user:expToLevel(island.kJobAdvancementLevel))
	user:warp(island.field.lithHarbor, 0)
end

return island
