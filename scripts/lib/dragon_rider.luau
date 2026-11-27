--!strict
-- Dragon Rider party quest (PQuest.img 1210, dragon_rider): the fields, mobs, rules and lines its scripts share
local dragonRider = {}

dragonRider.event = "dragon_rider"
dragonRider.pquest = 1210

dragonRider.field = {
	guestHouse = 910002000,
	dock = 240080000,
	skyRevive = 240080040,
	caveRevive = 240080050,
	sky1 = 240080100,
	sky2 = 240080200,
	edge = 240080300,
	trap = 240080400,
	nest = 240080500,
	forest = 240030102,
}

dragonRider.stage = {
	sky1 = 1,
	sky2 = 2,
	edge = 3,
	trap = 4,
	nest = 5,
}

-- The run's field for each stage, where a revived member walks back to
dragonRider.stageField = {
	dragonRider.field.sky1,
	dragonRider.field.sky2,
	dragonRider.field.edge,
	dragonRider.field.trap,
	dragonRider.field.nest,
}

dragonRider.mob = {
	dragonoir = 8300006,
	rider = 8300007,
}

dragonRider.npc = {
	matada = 2085000,
	doorway = 2085001,
	nestDoorway = 2085002,
	repentant = 2085003,
	tatamo = 2081000,
	guestTatamo = 9020016,
}

dragonRider.quest = {
	identity = 3757,
	towardsSky1 = 3758,
	towardsSky2 = 3759,
	repentance = 3761,
}

dragonRider.item = {
	dragonMossExtract = 4032531,
	magicSeed = 4031346,
}

-- Skill.wz 0001026 Soaring, taught on the root of the character's race
dragonRider.soaring = 1026

-- QuestInfo 1210 Special Reward by get_job_category, each with the Item.wz box whose reward lines it rolls
dragonRider.box = {
	[1] = { item = 2430376, table = 2022652 },
	[2] = { item = 2430377, table = 2022653 },
	[3] = { item = 2430379, table = 2022655 },
	[4] = { item = 2430378, table = 2022654 },
	[5] = { item = 2430380, table = 2022656 },
}

local extraBoxWeapons = {
	[2430376] = { 1232009, 1312094, 1322134, 1542047 },
	[2430377] = { 1212009, 1252009, 1552047 },
	[2430378] = { 1242009, 1362014 },
	[2430379] = { 1522013 },
	[2430380] = { 1222009 },
}
local extraWeaponChancePercent = 10

dragonRider.rules = {
	-- PQuest 1210 rewardEXP Normal, the tier Dimensional Schism pays
	stageExpPercent = 2,
	partyPoints = 100,
	-- Map.wz 240080300 places Dragonoir here in its copy 240080600
	dragonoirX = 1535,
	dragonoirY = 151,
	-- The Rider walks, so he lands on the Nest floor below the summon portals
	riderX = 0,
	riderY = -10,
	-- Map.wz 240080500 places the Nest Doorway here with hide 1, which the server never places
	nestDoorwayX = -1000,
	nestDoorwayY = -14,
	-- Beside the hidden Nest Doorway on the same floor
	repentantX = -850,
	repentantY = -10,
	finishPollSeconds = 1,
	-- Tatamo's Magic Seed price per seed: Item.wz holds only its sell price of 1
	magicSeedPrice = 30000,
}

-- Map.wz 240080400 area finish, around the boss00 portal
dragonRider.finishArea = "finish"

dragonRider.stageNotice = {
	[240080100] = "Defeat every Soaring Hawk and Soaring Eagle, then fly up to the portal in the sky.",
	[240080200] = "Defeat every Wyvern and the Soaring Griffey, then fly up to the portal in the sky.",
	[240080300] = "Dragonoir guards the edge of the sky. Defeat it and fly into the cave on the right.",
	[240080400] = "Rocks and spears fall in the Nest Entrance. Everyone must reach the right side to go on.",
	[240080500] = "Walk into the Nest to face the Dragon Rider.",
}

dragonRider.trapClearLine = "Everyone has reached the end of the Nest Entrance. The way to the Nest is open."
dragonRider.riderLine = "The Dragon Rider has appeared!"
dragonRider.riderDownLine = "The Dragon Rider has been defeated. Talk to the Crimson Sky Doorway to leave."
dragonRider.noSoaringLine = "You need the Soaring skill to take part in the Dragon Rider party quest. Ask Matada about it."

dragonRider.explainLines = {
	"The Dragon Rider has made his nest high in the Crimson Sky above Leafre. A party of #b3 to 6 adventurers of level 120 or above#k can chase him there.",
	"You'll fly across two skies full of Hawks and Wyverns, beat Dragonoir at the edge of the sky, dodge the traps of the Nest Entrance and face the Dragon Rider himself, all within 20 minutes. Everyone in your party needs #bSoaring#k, which Matada at the Crimson Sky Dock can tell you about.",
}

-- Out of the run to the field the leader started it from, else to the dock
function dragonRider.leave(user: User)
	if user.partyQuest ~= nil then
		user:leaveInstance()
	end
	user:warp(dragonRider.field.dock)
end

-- The race's Soaring id for this character
function dragonRider.soaringSkill(user: User): number
	return noviceSkillAsRace(dragonRider.soaring, user.job)
end

function dragonRider.hasSoaring(user: User): boolean
	return user:skillLevel(dragonRider.soaringSkill(user)) > 0
end

-- Each member's Special Reward box once per run, after the Rider is down. False keeps the member's turn open
function dragonRider.giveBox(speaker: Npc, user: User, state: { [string]: any }): boolean
	local rewarded = state.rewarded
	if type(rewarded) ~= "table" then
		rewarded = {}
		state.rewarded = rewarded
	end
	if rewarded[user.id] == true then
		return true
	end
	local box = dragonRider.box[jobCategory(user.job)]
	if box == nil then
		rewarded[user.id] = true
		speaker:sayOk("There is no reward box for your job.")
		return true
	end
	if not user:exchange({ [box.item] = 1 }) then
		speaker:sayOk("Make room in your Use inventory.")
		return false
	end
	rewarded[user.id] = true
	return true
end

-- A Special Reward box: one line of its paired Item.wz reward table, given in place of the box
function dragonRider.openBox(speaker: Npc, user: User, boxId: number)
	local box = nil
	for _, entry in dragonRider.box do
		if entry.item == boxId then
			box = entry
		end
	end
	if box == nil then
		return
	end
	local weapons = extraBoxWeapons[boxId]
	local itemId, count
	if weapons and math.random(100) <= extraWeaponChancePercent then
		itemId, count = weapons[math.random(#weapons)], 1
	else
		itemId, count = user:rollItemReward(box.table, boxId)
	end
	if itemId == 0 then
		speaker:sayOk("Make room in your Equip and Use inventories to open the box.")
		return
	end
	if itemId == nil or count == nil then
		log(`[Item] {boxId}: reward table {box.table} has no lines`)
		return
	end
	if not user:exchange({ [boxId] = -1, [itemId] = count }) then
		speaker:sayOk("Make room in your inventory to open the box.")
	end
end

return dragonRider
