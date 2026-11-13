--!strict
-- The Xenon ids: jobs, quests, NPCs, fields, items and skills of the class and its advancement line
local xenon = {}

xenon.kNotStarted = 0
xenon.kStarted = 1
xenon.kCompleted = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
xenon.kSharedInstance = 0

xenon.job = {
	jr = 3002,
	first = 3600,
	second = 3610,
	third = 3611,
	fourth = 3612,
}

-- Quest.wz lvmin of 23610, 23612, 23616 and 6611
xenon.level = {
	secondJob = 30,
	thirdJob = 60,
	fourthJob = 100,
	linkSkill = 70,
}

xenon.quest = {
	supplySystem = 23606,
	modalShift = 23608,
	secretInstructions = 23610,
	veritasFinest = 23611,
	onlyTheBrave = 23612,
	blackWingsHat1 = 23613,
	blackWingsHat2 = 23614,
	gettingCaught = 23615,
	identityCrisis = 23616,
	hybridLogicLink = 6611,
	-- In no Quest.wz table, holds only the field Veritas returns to (keys field and portal)
	veritasReturn = 23619,
}

xenon.npc = {
	-- Roo-D of the tutorial lab, the 23606 quest NPC
	rooDLab = 2159380,
	rooD = 2300000,
	dreamboat = 2300001,
	promathus = 2300002,
	promessa = 2300005,
	-- Npc.wz info/hide 1: the client shows him only after LP 828
	stephan = 2159421,
	lackey = 2159397,
	tonero = 3001104,
	claudine = 2159390,
	beryl = 2159391,
	gelimer = 2154009,
}

xenon.field = {
	edelstein = 310000000,
	secretPlaza = 310010000,
	roadToTheMine = 310040000,
	aquarium = 230000000,
	veritas = 230050000,
	caught = 931060030,
}

-- Map.wz portal names: Veritas sp, the Aquarium fromVeritas00 (goVeritas), Edelstein st00
xenon.portal = {
	veritasArrival = "sp",
	aquariumToVeritas = "fromVeritas00",
	edelsteinArrival = "st00",
}

xenon.item = {
	resistanceOrders = 2431239,
	blackWingsHat = 1003134,
}

xenon.medal = {
	memorySeeker = 1142575,
	secretAgent = 1142576,
	captainFreedom = 1142577,
	borderPatrol = 1142578,
}

-- The core controllers by stage: creation, 1st, 2nd, 3rd and 4th job
xenon.controllers = { 1353000, 1353001, 1353002, 1353003, 1353004 }

xenon.skill = {
	supplySurplus = 30020232,
	hybridLogic = 30020233,
	promessaEscape = 30021235,
	modalShift = 30021236,
}

-- Skill.wz 3002 maxLevel of the quest-taught beginner skills
xenon.beginnerSkillLevel = 1

xenon.mob = {
	-- Black Wings Goon, the 23615 kill
	goon = 9300643,
}

-- scripts/event names
xenon.event = {
	caught = "xenon_23615",
	mineRoad = "xenon_mine_road",
}

-- 23614's endmeso and Act.img money: the Black Wings Hat
xenon.hatPrice = 100000

-- FIELDOPT_TELEPORTITEMLIMIT: the fieldLimit bit no teleport item works in
xenon.kTeleportItemLimit = 0x40

-- Xenon 3002 and 3600-3612
function xenon.isXenon(job: number): boolean
	return job == xenon.job.jr or (job >= xenon.job.first and job <= xenon.job.fourth)
end

-- The controller one stage before this one, nil for the first
function xenon.previousController(controller: number): number?
	local index = table.find(xenon.controllers, controller)
	if index == nil or index == 1 then
		return nil
	end
	return xenon.controllers[index - 1]
end

function xenon.isStarted(user: User, questId: number): boolean
	return user:questState(questId) == xenon.kStarted
end

function xenon.isCompleted(user: User, questId: number): boolean
	return user:questState(questId) == xenon.kCompleted
end

return xenon
