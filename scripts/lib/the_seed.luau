--!strict
-- The Undersea Tower of Oz (PQuest.img 1351, client codename aquaris): fields, floors, lines and the shared flows
local theSeed = {}

theSeed.pquest = 1351
theSeed.topFloor = 50

theSeed.field = {
	lobby = 992000000,
}

theSeed.quest = {
	-- Hidden, in progress while the floor's stageOut gate is open: the 42008 tags of every stageOut layer
	gate = 42008,
	towerUnderTheSea = 42009,
	intoTheTower = 42010,
}

theSeed.item = {
	hotline = 2432461,
}

-- Effect.wz FloatNotice types of the tower's LP 186 speakers, and how long a line stays
theSeed.notice = {
	alicia = 147,
	second = 148,
	third = 149,
	ms = 7000,
}

-- CUserLocal::OnOpenUI 0x148B910: 208 opens CUITowerRank
theSeed.kRankUi = 208

theSeed.kQuestNotStarted = 0
theSeed.kQuestStarted = 1
theSeed.kQuestCompleted = 2

local kFieldsPerFloor = 1000
local kRestStep = 10
local kRestOffset = 5
local kGuardianStep = 10

type Floor = { objective: string }

-- What each floor asks, as Alicia says it on entry and the hotline repeats it
theSeed.floors = {
	[1] = { objective = "Cause tons of damage or eliminate a ton of monsters to overload the barrier to the next floor!" },
	[2] = { objective = "The path is invisible. Watch the markers light it up, and don't fall!" },
	[3] = { objective = "Gather 1,000 eggs and bet them on the duels. Winners double their bet!" },
	[4] = { objective = "Balance! Hunt on the side I name, never the other one, and score 300." },
	[5] = { objective = "Rest a moment. The climb goes on through the portal when you are ready." },
	[6] = { objective = "Hunt the slimes for points. A King Slime is worth thirty!" },
	[7] = { objective = "Protect the Injured Adventurer through every wave of Lupins!" },
	[8] = { objective = "Defeat 100 Volcano Bugs. Mind the eruptions!" },
	[9] = { objective = "One portal in each row is the right one. A wrong one sends you back up." },
	[10] = { objective = "The Giant Spider guards this floor. Defeat it before your lives run out!" },
	[11] = { objective = "Defeat 300 Flower Golems." },
	[12] = { objective = "Jump across to the exit. The traps send you back to the last checkpoint." },
	[13] = { objective = "Defend the Stone of Magic. Don't let the monsters reach it!" },
	[14] = { objective = "Shoot the targets down before your bullets or your time run out." },
	[15] = { objective = "Rest a moment. The climb goes on through the portal when you are ready." },
	[16] = { objective = "Defeat 200 Crocos and Ligators." },
	[17] = { objective = "Find your way to the exit in the dark." },
	[18] = { objective = "Gather 10 Coconuts from the boxes and the trees." },
	[19] = { objective = "Escort Fleta safely to the end of the path." },
	[20] = { objective = "The Tin Woodman guards this floor. Defeat him before your lives run out!" },
	[21] = { objective = "Defeat 300 monsters, then defeat Eliza." },
	[22] = { objective = "Jump the clouds to the exit. Every fall costs a minute!" },
	[23] = { objective = "Raise all four card stones with the right cards." },
	[24] = { objective = "Name each song you hear. A wrong answer costs five minutes!" },
	[25] = { objective = "Rest a moment. The climb goes on through the portal when you are ready." },
	[26] = { objective = "Defeat 300 Orange Ancient Slimes. Offerings on the altar call more of them." },
	[27] = { objective = "Guess the safe portal on every tier to reach the exit." },
	[28] = { objective = "Defeat the monsters that show themselves only while the light is struck." },
	[29] = { objective = "Turn Red Sand Powder into crystals and offer the number the altar asks for." },
	[30] = { objective = "The Cowardly Lion guards this floor. Defeat him before your lives run out!" },
	[31] = { objective = "Defeat 200 Insectivore Slimes, and spare the fairies!" },
	[32] = { objective = "Defeat every Blue Ancient Slime on the upper ledges." },
	[33] = { objective = "Follow the arrows through the maze. Keys turn them." },
	[34] = { objective = "Gather 10 Yellow Leather, then 10 Purple Leather." },
	[35] = { objective = "Rest a moment. The climb goes on through the portal when you are ready." },
	[36] = { objective = "Listen to the mushrooms and repeat their song." },
	[37] = { objective = "Defeat 100 of each of the four monsters." },
	[38] = { objective = "Hunt only the monster the screen shows for Dark Energy." },
	[39] = { objective = "Answer ten questions in a row. One mistake is forgiven." },
	[40] = { objective = "The Scarecrow guards this floor. Burn him before your lives run out!" },
	[41] = { objective = "Jump your way to the exit." },
	[42] = { objective = "Defeat 30 of each monster, then jump to the exit." },
	[43] = { objective = "How well do you remember this climb? Answer my seven questions." },
	[44] = { objective = "Jump your way to the exit." },
	[45] = { objective = "Rest a moment. The climb goes on through the portal when you are ready." },
	[46] = { objective = "Defeat 200 Wyverns." },
	[47] = { objective = "Find the switch that opens the way to the Door, then break it." },
	[48] = { objective = "Escort Fleta, and stay close to her at every stop!" },
	[49] = { objective = "Tell Dorothy's Illusion which monster hides in the cage, five times. A wrong answer costs five minutes!" },
	[50] = { objective = "Dorothy waits at the top. Defeat her before your lives run out!" },
} :: { [number]: Floor }

theSeed.sealedLine = "The path is still sealed. Clear this floor first."

function theSeed.fieldOf(floor: number): number
	return theSeed.field.lobby + floor * kFieldsPerFloor
end

-- 0 for the lobby, 1-50 for a floor, -1 outside the tower
function theSeed.floorOf(fieldId: number): number
	local floor = math.floor((fieldId - theSeed.field.lobby) / kFieldsPerFloor)
	if fieldId < theSeed.field.lobby or floor > theSeed.topFloor then
		return -1
	end
	return floor
end

function theSeed.isRest(floor: number): boolean
	return floor > 0 and floor < theSeed.topFloor and floor % kRestStep == kRestOffset
end

function theSeed.isGuardian(floor: number): boolean
	return floor > 0 and floor % kGuardianStep == 0
end

-- 1-6: the stretch that holds the floor, or the one a rest floor starts
function theSeed.stretchOf(floor: number): number
	if floor < kRestOffset then
		return 1
	end
	return math.floor((floor - kRestOffset) / kRestStep) + 2
end

function theSeed.eventOf(stretch: number): string
	return `the_seed_{stretch}`
end

-- The first and last climbing floor of a stretch
function theSeed.stretchFloors(stretch: number): (number, number)
	if stretch == 1 then
		return 1, kRestOffset - 1
	end
	local first = kRestOffset + (stretch - 2) * kRestStep + 1
	return first, math.min(first + kRestStep - 2, theSeed.topFloor)
end

-- The rest floor a stretch starts from, nil for the first
function theSeed.restBefore(stretch: number): number?
	if stretch == 1 then
		return nil
	end
	return kRestOffset + (stretch - 2) * kRestStep
end

-- Floors with more than one map list the others here, the stage field first
theSeed.extraFields = {
	[14] = { 992014000, 992014001 },
} :: { [number]: { number } }

-- The stage field of a floor: 14F's stage is its clear room, which holds out00
theSeed.stageField = {
	[14] = 992014002,
} :: { [number]: number }

-- A stretch's fields and stages: script clears, out00 to the next floor, the last out to its rest floor
function theSeed.stretch(stretch: number, overrides: { [number]: { [string]: any } }?): ({ number }, { { [string]: any } })
	local first, last = theSeed.stretchFloors(stretch)
	local fields: { number } = {}
	local stages: { { [string]: any } } = {}
	for floor = first, last do
		for _, extra in theSeed.extraFields[floor] or {} do
			table.insert(fields, extra)
		end
		local fieldId = theSeed.stageField[floor] or theSeed.fieldOf(floor)
		table.insert(fields, fieldId)
		local stage: { [string]: any } = { field = fieldId, clear = { kind = "script" } }
		if floor < theSeed.topFloor then
			local leaves = floor == last
			stage.exit = { portal = "out00", to = theSeed.fieldOf(floor + 1), leaves = leaves }
		end
		local override = if overrides ~= nil then overrides[floor] else nil
		if override ~= nil then
			for key, value in override do
				stage[key] = value
			end
		end
		table.insert(stages, stage)
	end
	return fields, stages
end

-- The partyQuest table every stretch shares
function theSeed.partyQuest(stretch: number): { [string]: any }
	local rest = theSeed.restBefore(stretch)
	return {
		pquest = theSeed.pquest,
		entryFields = { if rest ~= nil then theSeed.fieldOf(rest) else theSeed.field.lobby },
		memberMin = 1,
		memberMax = 6,
		solo = true,
		leaderOnly = true,
		closeBelowMin = false,
		pullParty = true,
		leaderLeave = "continue",
		timeLimit = 0,
	}
end

function theSeed.say(user: User, text: string)
	user:weatherNotice(text, theSeed.notice.alicia, theSeed.notice.ms)
end

-- The title medals of floors 5, 10, ... 50 (1142686-1142695), each recorded by its quest (32025-32034)
theSeed.medal = {
	firstItem = 1142686,
	firstQuest = 32025,
	step = 5,
	roomLine = "Make room in your Equip inventory to receive your Tower of Oz medal.",
}

-- The medal and title quest of a medal floor, nil for any other floor
function theSeed.medalOf(floor: number): (number?, number?)
	local step = theSeed.medal.step
	if floor < step or floor > theSeed.topFloor or floor % step ~= 0 then
		return nil, nil
	end
	local index = math.floor(floor / step) - 1
	return theSeed.medal.firstItem + index, theSeed.medal.firstQuest + index
end

-- A guardian medal needs that floor cleared once; a rest medal needs the rest reached in a climb
local function earnedMedal(user: User, medalFloor: number, floor: number): boolean
	if medalFloor <= user.seed:bestFloor() then
		return true
	end
	return medalFloor == floor and theSeed.isRest(floor) and user.seed:phase() == "resting"
end

-- Every medal the climbs have earned that the character lacks; holding it lets the client start its quest
function theSeed.awardMedals(user: User, floor: number)
	for medalFloor = theSeed.medal.step, theSeed.topFloor, theSeed.medal.step do
		local item, quest = theSeed.medalOf(medalFloor)
		if
			item ~= nil
			and quest ~= nil
			and earnedMedal(user, medalFloor, floor)
			and user:questState(quest) ~= theSeed.kQuestCompleted
			and not user:hasItem(item)
			and not user:isWearing(item)
		then
			if not user:canHold(item) then
				user:message(theSeed.medal.roomLine)
				return
			end
			user:gainItem(item)
		end
	end
end

-- q32025s .. q32034s: the title quest starts and ends at once while the medal is held
function theSeed.recordMedal(user: User, quest: Quest)
	if quest.state == theSeed.kQuestNotStarted and not quest:start() then
		return
	end
	if quest.state == theSeed.kQuestStarted and quest:complete() then
		user:message(`You obtained the <{quest.name}> medal.`)
	end
end

-- stageEnter_<N>: Alicia names the floor's task
function theSeed.enterFloor(user: User, floor: number)
	-- A member here with no rested run would refuse the party's next entry
	if theSeed.isRest(floor) and user.seed:phase() ~= "resting" then
		user:message("You have no climb to go on with. Back to the lobby.")
		user:warp(theSeed.field.lobby)
		return
	end
	local info = theSeed.floors[floor]
	if info ~= nil then
		theSeed.say(user, info.objective)
	end
	theSeed.awardMedals(user, floor)
end

-- Restarts and same-field warps rerun stageEnter, so a member hears it once
function theSeed.enterFloorOnce(user: User, floor: number)
	local run = user.partyQuest
	if run ~= nil then
		local greeted = run.state.greeted
		if greeted == nil then
			greeted = {}
			run.state.greeted = greeted
		end
		local key = `{floor}:{user.id}`
		if greeted[key] then
			return
		end
		greeted[key] = true
	end
	theSeed.enterFloor(user, floor)
end

-- A move inside the user's field (LP 579), a same-field warp where the teleport is refused
function theSeed.teleport(user: User, portal: string)
	if not user:teleport(portal) then
		user:warp(user.fieldId, portal)
	end
end

theSeed.safeZoneExit = "in00"

-- safeZoneTrap: the ring around a floor's spawn sends the climber down to the floor's start
function theSeed.leaveSafeZone(user: User)
	theSeed.teleport(user, theSeed.safeZoneExit)
end

-- The checkpoint a member falls back to: the last one passed, from the run's checkpoint list of the field
function theSeed.checkpointOf(user: User): string?
	local run = user.partyQuest
	local lists = if run ~= nil then run.state.checkpoints else nil
	local list = if lists ~= nil then lists[user.fieldId] else nil
	if list == nil or #list == 0 then
		return nil
	end
	local chosen = list[1].portal
	for _, point in list do
		if user.x >= point.x then
			chosen = point.portal
		end
	end
	return chosen
end

-- Joins the counts of a floor with several kill goals into one top line
theSeed.progressSeparator = "    "

-- The top line of a kill goal, on every kill
function theSeed.progress(instance: Instance, kills: number, goal: number)
	instance:staticScreenMessage(0, `Monsters defeated: {math.min(kills, goal)} / {goal}`)
end

-- enterLobby: the result of an ended run, the first slot, the closed gate, a medal the last floor earned
function theSeed.enterLobby(user: User)
	local seed = user.seed
	seed:settle()
	seed:initSlots()
	seed:gate(false)
	theSeed.awardMedals(user, theSeed.floorOf(user.fieldId))
	-- Last: a first visit warps to the intro scenes or opens Alicia's Soul
	require("lib/the_seed_intro").onLobby(user)
end

-- goTo1F: the lobby's portal to 1F
function theSeed.startClimb(user: User)
	local refusal = user.seed:checkEntry(false)
	if refusal ~= nil then
		user:message(refusal)
		return
	end
	user:createInstance(theSeed.eventOf(1), nil, true)
end

local function toLobby(user: User)
	if user.fieldId ~= theSeed.field.lobby then
		user:warp(theSeed.field.lobby)
	end
end

-- Ends the run; the instance queues the lobby warp, a shared field warps here
function theSeed.finish(user: User, reason: string)
	local ended, warped = user.seed:finish(reason)
	if not ended or not warped then
		toLobby(user)
	end
end

-- stageOut where no stage exit took the portal: a rest floor or the top floor
function theSeed.stageOut(user: User, portal: Portal)
	local floor = theSeed.floorOf(user.fieldId)
	if theSeed.isRest(floor) then
		local seed = user.seed
		if seed:phase() ~= "resting" then
			user:message("You have no climb to go on with. Back to the lobby.")
			toLobby(user)
			return
		end
		local refusal = seed:checkEntry(true)
		if refusal ~= nil then
			user:message(refusal)
			portal:refuse()
			return
		end
		user:createInstance(theSeed.eventOf(theSeed.stretchOf(floor)), nil, true)
	end
	if user:questState(theSeed.quest.gate) ~= theSeed.kQuestStarted then
		user:message(theSeed.sealedLine)
		portal:refuse()
		return
	end
	if floor == theSeed.topFloor then
		theSeed.finish(user, "cleared")
		return
	end
	portal:refuse()
end

-- outAquaris: the lobby's way out, back through the Dimensional Mirror's record
function theSeed.leaveTower(user: User)
	require("lib/dimensional_mirror").leave(user, "seed")
end

-- consume_24324xx: a Stupid Pill set in the first open slot
function theSeed.equipPill(user: User, itemId: number)
	local refusal = user.seed:equipPill(itemId)
	if refusal ~= nil then
		user:message(refusal)
		return
	end
	user:message("The pill is set. Your next climb starts with its time added.")
end

-- Oz Point Pouches: a uniform roll in min..max
theSeed.pouches = {
	[2432464] = { min = 300, max = 500 },
	[2432502] = { min = 100, max = 300 },
	[2432503] = { min = 1, max = 100 },
} :: { [number]: { min: number, max: number } }

-- consume_2432464 / 2432502 / 2432503: an Oz Point Pouch opened for its range
function theSeed.openPouch(user: User, itemId: number)
	local pouch = theSeed.pouches[itemId]
	if pouch == nil then
		user:message("This pouch is empty.")
		return
	end
	if not user:removeItem(itemId) then
		return
	end
	local points = math.random(pouch.min, pouch.max)
	local balance = user.seed:addPoints(points)
	user:message(`You gained {points} Oz Points. You now have {balance}.`)
end

-- Floors whose hotline restart starts the whole floor over, by the floor module that runs it
theSeed.restartModules = {
	[33] = "lib/the_seed_floors_4",
} :: { [number]: string }

-- consume_2432461: the Clever Lady Hotline, kept after use
function theSeed.hotline(npc: Npc, user: User)
	local floor = theSeed.floorOf(user.fieldId)
	if floor < 1 or not user.seed:active() then
		npc:sayOk("Hello? You'll have to be climbing the tower before I can help you.")
		return
	end
	local options = {
		"Tell me about this floor.",
		"Exit the Tower.",
	}
	local checkpoint = theSeed.checkpointOf(user)
	local restart = theSeed.restartModules[floor]
	if checkpoint ~= nil or restart ~= nil then
		table.insert(options, "Return to the beginning.")
	end
	local choice = npc:askMenu("This is Alicia. What do you need?", options)
	if choice == 0 then
		theSeed.enterFloor(user, floor)
	elseif choice == 1 then
		if npc:askYesNo("Leave the tower now? Your climb ends here.") then
			theSeed.finish(user, "hotline")
		end
	elseif choice == 2 and restart ~= nil then
		require(restart).hotlineRestart(npc, user, floor)
	elseif choice == 2 and checkpoint ~= nil then
		theSeed.teleport(user, checkpoint)
	end
end

local function slotName(value: number): string
	if value < 0 then
		return "locked"
	elseif value == 0 then
		return "empty"
	end
	return `stone {value}`
end

local function emptySlot(npc: Npc, user: User)
	local slots = user.seed:slots()
	local names: { string } = {}
	for index, value in slots do
		table.insert(names, `Slot {index}: {slotName(value)}`)
	end
	local slot = npc:askMenu("Which slot should I empty? The pill in it is lost.", names) + 1
	if not user.seed:clearSlot(slot) then
		npc:sayOk("That slot holds no pill.")
		return
	end
	npc:sayOk(`Slot {slot} is empty now.`)
end

-- Alicia's Soul (2540000) in the lobby
function theSeed.alicia(npc: Npc, user: User)
	local intro = require("lib/the_seed_intro")
	if intro.aliciaQuest(npc, user) then
		return
	end
	local seed = user.seed
	local choice = npc:askMenu("I hope you're dumb enough to help me. I...mean that in a good way. What is it?", {
		"Check the rankings.",
		"Open another pill slot.",
		"Empty a pill slot.",
		"Hand over my Ring Box.",
		"Show me the story again.",
		"Tell me about the tower.",
		"I lost my Clever Lady Hotline.",
	})
	if choice == 0 then
		user:openUI(theSeed.kRankUi)
	elseif choice == 1 then
		local refusal = seed:unlockSlot()
		npc:sayOk(refusal or "Another slot is open. Don't forget to take your Stupid Pills!")
	elseif choice == 2 then
		emptySlot(npc, user)
	elseif choice == 3 then
		local refusal = seed:claimBox()
		npc:sayOk(refusal or "Here is the Ring Box you earned.")
	elseif choice == 4 then
		if npc:askYesNo("Shall I show you how this tower came to be?") then
			intro.replay(user)
		end
	elseif choice == 6 then
		intro.replaceHotline(npc, user)
	else
		npc:sayOk(
			"Climb as high as you can before your time runs out. Every five floors you may rest, and every ten a guardian waits. Set #bStupid Pills#k in your slots here to start with more time."
		)
	end
end

return theSeed
