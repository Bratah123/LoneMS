--!strict
-- Tower of Oz floors 36-44 (event the_seed_5): each floor's rule, its scripts and its hooks
local theSeed = require("lib/the_seed")

local floors = {}

floors.stretch = 5
local kFirstFloor, kLastFloor = theSeed.stretchFloors(floors.stretch)

-- Every tower map's first portal is its spawn point sp
local kStartPortal = 0
local kTimerPattern = "^(%d+):(.+)$"

local kPassword, kQuartet, kDarkEnergy, kQuiz, kScarecrow, kForest, kBeetles, kRecall, kPlayground =
	36, 37, 38, 39, 40, 41, 42, 43, 44

type Point = { x: number, y: number }
type Question = { text: string, options: { string }, answer: number }

floors.floor = {
	-- Secreta (2540003) plays a password on the four mushroom reactors; it grows from 3 notes to 12
	[kPassword] = {
		npc = 2540003,
		-- Reactor.wz 9260008-9260011 (aquamush0-3): Orange Mushroom, Snail, Ribbon Pig, Slime
		mushrooms = { 9260008, 9260009, 9260010, 9260011 },
		names = { "Orange Mushroom", "Snail", "Ribbon Pig", "Slime" },
		effects = {
			"Map/Effect2.img/aquaris/36F_1",
			"Map/Effect2.img/aquaris/36F_2",
			"Map/Effect2.img/aquaris/36F_3",
			"Map/Effect2.img/aquaris/36F_4",
		},
		voices = {
			"Voice.img/aquaris/Quiz_36F/Mushroom",
			"Voice.img/aquaris/Quiz_36F/Snail",
			"Voice.img/aquaris/Quiz_36F/Pig",
			"Voice.img/aquaris/Quiz_36F/Slime",
		},
		length = 12,
		firstRound = 3,
		noteSeconds = 1,
		greetLine = "Please help me solve this impossible riddle! I'll play the password, so listen closely.",
		roundLine = "The next part of the password has %d notes. Listen!",
		playingLine = "Shh! Listen to the password.",
		hitLine = "Now hit the mushrooms in the order you heard!",
		notHeardLine = "Talk to Secreta first. She'll play the password.",
		rightLine = "Correct! %d / %d",
		roundDoneLine = "That part is right! Talk to Secreta to hear the next part.",
		wrongLine = "Wrong! The password changed. Talk to Secreta to hear the new one.",
		doneLine = "That's the whole password! The barrier is open.",
		clearedLine = "You did it! Go on to the next floor.",
	},
	-- 100 of each of the four Sahel monsters
	[kQuartet] = {
		goal = 100,
		progressStep = 10,
		mobs = {
			{ id = 9309016, name = "Meerkats" },
			{ id = 9309017, name = "Kiyos" },
			{ id = 9309018, name = "Sand Rats" },
			{ id = 9309019, name = "Scorpions" },
		},
		progressLine = "%s defeated: %d / %d",
	},
	-- The explorer (2540006) starts the hunt; only the monster the screen shows holds Dark Energy
	[kDarkEnergy] = {
		npc = 2540006,
		mobs = {
			{ id = 9309020, name = "Peach Monkey", effect = "Map/Effect2.img/aquaris/38F_1" },
			{ id = 9309021, name = "Grizzly", effect = "Map/Effect2.img/aquaris/38F_2" },
			{ id = 9309022, name = "Panda", effect = "Map/Effect2.img/aquaris/38F_3" },
		},
		perKill = 10,
		goal = 1000,
		progressStep = 100,
		changeSeconds = 10,
		introLine = "These monsters are leaking Dark Energy. Only one kind holds it at a time, and it keeps changing. Hunt the one I point out!",
		huntLine = "The %s holds the Dark Energy right now!",
		targetLine = "The Dark Energy moved to the %s!",
		progressLine = "Dark Energy: %d / %d",
		doneLine = "The Dark Energy is gone! The barrier is open.",
	},
	-- The One Who Loves Quizzes (2540008): 10 right in a row, one mistake forgiven
	[kQuiz] = {
		npc = 2540008,
		goal = 10,
		forgiven = 1,
		askLine = "Hey you... do you want to answer some questions for me? Perhaps it will lift the barrier to the next floor.",
		laterLine = "Come back when you're ready to think.",
		whoseLine = "#rWhose line is this?#k\r\n",
		rightLine = "Correct! That's %d in a row.",
		forgivenLine = "Wrong! I'll let that one slide. Next question!",
		resetLine = "Wrong again! Your streak is back to zero. Talk to me when you want to try again.",
		doneLine = "Ten in a row! You know your stuff. The barrier is open.",
		clearedLine = "You have already answered all my questions! Please go on to the next floor.",
		pool = {
			{ text = "What is the name of the broker residing in Magatia?", options = { "Han the Broker", "Jerry", "Morgan" }, answer = 1 },
			{ text = "What is the name of the buddy list admin in Lith Harbor?", options = { "Robert Holly", "Mr. Kim", "Mr. Goldstein" }, answer = 3 },
			{ text = "What is the name of the buddy list admin in Ludibrium?", options = { "Mr. Goldstein", "Robert Holly", "Seppy" }, answer = 2 },
			{ text = "What is the name of the dog sitting next to the Dimensional Mirror in Orbis?", options = { "Moppie", "Moppet", "Muppet" }, answer = 1 },
			{ text = "What is the name of the current council president in Edelstein?", options = { "Albert", "Brighton", "Anthony" }, answer = 3 },
			{ text = "What is the name of the former council president in Edelstein?", options = { "Anthony", "Checky", "Albert" }, answer = 3 },
			{ text = "What is the name of the grandma guarding the Great Temple in Pantheon?", options = { "Fenelle", "Selene", "Velderoth" }, answer = 2 },
			{ text = "What is the name of the helmsman of Riena Strait Glacial Observatory?", options = { "Dachi", "Helmsman Tanya", "Helmsman Gorilla" }, answer = 2 },
			{ text = "What is the name of the Humanoid residing in Magatia?", options = { "Humanoid A", "Humanoid B", "Han the Broker" }, answer = 1 },
			{ text = "What is the name of the kid monk in front of the Golden Temple entrance?", options = { "Ritaya", "Noi", "Tthaya" }, answer = 2 },
			{ text = "What is the name of the merchant on the Nautilus?", options = { "Gali", "Dondlass", "Morgan" }, answer = 1 },
			{ text = "What is the name of the pet master in Ellinia?", options = { "Arwen the Fairy", "Rowen the Fairy", "Mar the Fairy" }, answer = 3 },
			{ text = "What is the name of the plastic surgeon in Ariant?", options = { "Aldin", "Lila", "Zaid" }, answer = 1 },
			{ text = "What is the name of the skin care expert in Ariant?", options = { "Ahmad", "Lila", "Aldin" }, answer = 2 },
			{ text = "What is the name of the storage keeper in Ludibrium?", options = { "Pusla", "Robert Holly", "Seppy" }, answer = 3 },
			{ text = "What is the name of the storage keeper in Rien?", options = { "Pusla", "Seppy", "Puno" }, answer = 1 },
			{ text = "What is the name of the storage keeper on the Nautilus?", options = { "Pusla", "Dondlass", "Gali" }, answer = 2 },
			{ text = "What is the name of the street sweeper in Edelstein?", options = { "Checky", "Anthony", "Brighton" }, answer = 3 },
			{ text = "What is the name of the town mascot of Edelstein?", options = { "Checky", "Brighton", "Bastille" }, answer = 1 },
			{ text = "What is the name of the warp helper in Herb Town?", options = { "Mr. Ku", "Crane", "So Won" }, answer = 2 },
			{ text = "What is the name of the weapon merchant in Ariant?", options = { "Aldin", "Jasmin", "Zaid" }, answer = 3 },
			{ text = "What is the name of the weapon seller on the Nautilus?", options = { "Morgan", "Dondlass", "Rodos" }, answer = 1 },
			{ text = "Who in Kerning City can repair items?", options = { "Icarus", "JM From tha Streetz", "Nella" }, answer = 2 },
			{ text = "Who is the item creator in front of the Sleepywood Hotel?", options = { "Sabitrama", "John", "Chrishrama" }, answer = 3 },
			{ text = "Who is the merchant in the Golden Temple?", options = { "Ms. Tang", "Dao", "Mr. Yoo" }, answer = 1 },
			{ text = "Who is the merchant in Gold Beach Resort?", options = { "Ms. Tang", "Mason", "Tofu" }, answer = 2 },
			{ text = "Who is the warrior job instructor in the Warriors' Sanctuary?", options = { "River", "Blackbull", "Dances with Balrog" }, answer = 3 },
			{ text = "Who is the weapon seller in Perion?", options = { "River", "Mr. Smith", "Harry" }, answer = 1 },
			{ text = "Who is the subway worker next to the Ticket Gate in Kerning City?", options = { "Bell", "Jake", "Icarus" }, answer = 2 },
			{ text = "Are you asking me if I can see in front of me? Of course I can!", options = { "Moonbeam", "Checky", "Puno" }, answer = 3 },
			{ text = "Do you want to learn how to achieve spiritual enlightenment?", options = { "No Gong", "Mr. Do", "Do Gong" }, answer = 1 },
			{ text = "Grendel the Really Old is not a bad person, but his students...", options = { "Rowen the Fairy", "Arwen the Fairy", "Mar the Fairy" }, answer = 2 },
			{ text = "If you have the Scroll of Secrets, give it to me!", options = { "Yulia", "Clara", "Geanie" }, answer = 3 },
			{ text = "I can only do this by myself for so long...", options = { "Anne", "Bruce", "Rina" }, answer = 1 },
			{ text = "I can't wait for these kids to grow up!", options = { "Moonbeam", "Patience", "Bran" }, answer = 2 },
			{ text = "I found him, so I'll take care of him!", options = { "Patience", "Brook", "Moonbeam" }, answer = 3 },
			{ text = "I gotta say, I look pretty good in an apron.", options = { "Elex", "Brighton", "Belle" }, answer = 1 },
			{ text = "I need more firewood for the furnace.", options = { "Patience", "Timber", "Sally" }, answer = 2 },
			{ text = "I need to send these herbs to Tae Sang fast...", options = { "Mu Tan", "Lan Ming", "Mr. Ku" }, answer = 3 },
			{ text = "I serve the ancient Nova deities.", options = { "Fenelle", "Selene", "Kylan" }, answer = 1 },
			{ text = "I will never let go of thieves who try to steal from me.", options = { "Lisa", "Harry", "James" }, answer = 2 },
			{ text = "I'm worried that monsters these days are much more ferocious...", options = { "Olaf", "Harry", "Lisa" }, answer = 3 },
			{ text = "Just look at me! So strong. Don't be jealous.", options = { "Olaf", "Elex", "James" }, answer = 1 },
			{ text = "Life is transitory. As time passes, the world will change.", options = { "No Gong", "Do Gong", "Mr. Do" }, answer = 2 },
			{ text = "My friend Arwen is still pretty uncomfortable around humans.", options = { "Mar the Fairy", "Wing the Fairy", "Rowen the Fairy" }, answer = 3 },
			{ text = "My hands aren't what they used to be. I really need to get me an apprentice...", options = { "Potter", "Mr. Ku", "Mu Tan" }, answer = 1 },
			{ text = "Nice weather, isn't it? It's a great day to enjoy a walk with my pet, Muffins.", options = { "Bavan", "Bastille", "Anthony" }, answer = 2 },
			{ text = "Nothing like a good set of Pirate digs, mates!", options = { "Kyrin", "Bonnie", "Rodos" }, answer = 3 },
			{ text = "Outsiders can never be trusted.", options = { "Faculty Head Kalayan", "Headmistress Ivana", "Bastille" }, answer = 1 },
			{ text = "Pirates are the best! You want a piece of me?", options = { "Kyrin", "Valerie", "Bonnie" }, answer = 2 },
			{ text = "So much homework... And so much studying to do... Man, I'm swamped.", options = { "Jake", "Mar the Fairy", "Wing the Fairy" }, answer = 3 },
			{ text = "That smell in the air sure does make the fur stand up, don't it?", options = { "Alviola", "Putan", "Alvesh" }, answer = 1 },
			{ text = "The seas have grown fat as an orca, eh?", options = { "Alvesh", "Putan", "Barbara" }, answer = 2 },
			{ text = "This room is not open to the public.", options = { "Delv", "Red Sign", "Olson" }, answer = 3 },
			{ text = "We must work together.", options = { "Lakelis", "Nana", "Yulia" }, answer = 1 },
			{ text = "Where are all my research notes? And my fairy comics?", options = { "Lyn the Fairy", "Cootie the Really Small", "Faculty Head Kalayan" }, answer = 2 },
			{ text = "Won't somebody bring me some food? I'm starving?", options = { "Swindle", "Sally", "Lumps" }, answer = 3 },
			{ text = "Work is important, but eating is crucial!", options = { "Bavan", "Lakelis", "Checky" }, answer = 1 },
			{ text = "I'm collecting herbs...", options = { "Chrishrama", "Sabitrama", "Chen Ji" }, answer = 2 },
		} :: { Question },
	},
	-- The Scarecrow 9309203 at (1500, 155); the floor's deathCount gives each member 10 lives
	[kScarecrow] = {
		guardian = 9309203,
		clone = 9309204,
		at = { x = 1500, y = 155 },
		doneLine = "The Scarecrow is burned to ashes! The barrier is open.",
	},
	-- The fieldType 21 jump floor: the gold key board starts at 0, out00 is the goal
	[kForest] = {
		score = 0,
		reachedLine = "You made it through! Take the portal again to go up.",
	},
	-- 30 of each Leafre monster, under falling rocks; a fall at the bottom right goes back to in00
	[kBeetles] = {
		goal = 30,
		progressStep = 10,
		mobs = {
			{ id = 9309023, name = "Beetles" },
			{ id = 9309024, name = "Dual Beetles" },
			{ id = 9309025, name = "Harps" },
			{ id = 9309026, name = "Blood Harps" },
		},
		progressLine = "%s defeated: %d / %d",
		start = "in00",
		trapLine = "You fell! Back to the start of the floor.",
		warnLine = "Careful! A fall from here sends you back to the start.",
		rainLine = "The rampant magic is ripping chunks out of the ceiling. Watch your head!",
		-- Effect/BasicEff.img/ObtacleAtom 22-24: large, medium and small falling stones
		rocks = {
			{ type = 22, radius = 78 },
			{ type = 23, radius = 51 },
			{ type = 24, radius = 30 },
		},
		rainSeconds = 6,
		rocksPerWave = 8,
		damagePercent = 40,
		-- 992042000 VR: x -890..3960, top -1430, bottom 640
		minX = -850,
		maxX = 3920,
		skyY = -1430,
		fallDistance = 2070,
		speed = 300,
		speedFactor = 1,
		straightDown = 0,
		staggerMs = 3000,
	},
	-- Fleta (2540011) asks 7 questions about this climb; a wrong answer costs a Jr. Newtie hunt
	[kRecall] = {
		npc = 2540011,
		questions = 7,
		newtie = 9309027,
		tasks = { 10, 20, 30 },
		restartAfter = 4,
		lowestFloor = 1,
		lastAskedFloor = 42,
		greetLine = "Hmph. If you made it this far, it'll be a very easy test for you. Don't be afraid.",
		taskLeftLine = "You still have %d Jr. Newties to defeat before I ask again.",
		rightLine = "Correct! %d / %d",
		wrongLine = "Wrong! Defeat %d Jr. Newties, then come back and try that one again.",
		restartLine = "That's too many wrong answers. We start the test over from the top.",
		taskLine = "Jr. Newties defeated: %d / %d",
		taskDoneLine = "That's enough Jr. Newties. Talk to Fleta again.",
		doneLine = "You really do remember your climb. The barrier is open.",
		clearedLine = "You passed my test. Go on.",
		-- A wrong option moves the true value by at least this much, or by this share of it
		minSpread = 2,
		spreadPercent = 30,
		minSecondsSpread = 20,
		killsLine = "How many monsters did you defeat on %dF?",
		secondsLine = "How long did %dF take you?",
		deathsLine = "How many times did you fall in battle on %dF?",
		pillsLine = "How many Stupid Pills did your climb start with?",
		longestLine = "Which of these floors took you the longest?",
		mostKillsLine = "On which of these floors did you defeat the most monsters?",
		floorOption = "%dF",
		timeOption = "%d:%02d",
	},
	[kPlayground] = {
		score = 0,
		reachedLine = "You made it through! Take the portal again to go up.",
	},
}

floors.stages = {
	[kQuartet] = {
		clear = {
			kind = "killCount",
			mobs = {
				[floors.floor[kQuartet].mobs[1].id] = floors.floor[kQuartet].goal,
				[floors.floor[kQuartet].mobs[2].id] = floors.floor[kQuartet].goal,
				[floors.floor[kQuartet].mobs[3].id] = floors.floor[kQuartet].goal,
				[floors.floor[kQuartet].mobs[4].id] = floors.floor[kQuartet].goal,
			},
		},
	},
	[kBeetles] = {
		clear = {
			kind = "killCount",
			mobs = {
				[floors.floor[kBeetles].mobs[1].id] = floors.floor[kBeetles].goal,
				[floors.floor[kBeetles].mobs[2].id] = floors.floor[kBeetles].goal,
				[floors.floor[kBeetles].mobs[3].id] = floors.floor[kBeetles].goal,
				[floors.floor[kBeetles].mobs[4].id] = floors.floor[kBeetles].goal,
			},
		},
	},
}

-- The guardian floor's lives: Map.wz deathCount 10, per member, the LP 652 count window
floors.lives = {
	count = "field",
	fields = { theSeed.fieldOf(kScarecrow) },
	display = "deathCountInfo",
}

local function stateOf(instance: Instance): { [string]: any }
	local state = instance.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
	end
	return state
end

local function floorState(instance: Instance, floor: number): { [string]: any }
	local state = stateOf(instance)
	local found = state.floors[floor]
	if found == nil then
		found = {}
		state.floors[floor] = found
	end
	return found
end

-- The same floor table seen from a script run by a member, nil outside the run
local function runFloor(user: User, floor: number): ({ [string]: any }?, PartyQuest?)
	local run = user.partyQuest
	if run == nil or user.fieldId ~= theSeed.fieldOf(floor) then
		return nil, nil
	end
	local state = run.state
	if state.floors == nil then
		state.floors = {}
		state.started = {}
		state.cleared = {}
	end
	local found = state.floors[floor]
	if found == nil then
		found = {}
		state.floors[floor] = found
	end
	return found, run
end

local function runCleared(run: PartyQuest, floor: number): boolean
	local cleared = run.state.cleared
	return cleared ~= nil and cleared[floor] == true
end

local function timerName(floor: number, what: string): string
	return `{floor}:{what}`
end

local function fieldOf(instance: Instance, floor: number): Field?
	return instance:field(theSeed.fieldOf(floor))
end

local function notice(instance: Instance, floor: number, text: string)
	local field = fieldOf(instance, floor)
	if field ~= nil then
		field:weatherNotice(text, theSeed.notice.alicia, theSeed.notice.ms)
	end
end

local function shuffled(list: { any }): { any }
	local copy = table.clone(list)
	for index = #copy, 2, -1 do
		local other = math.random(1, index)
		copy[index], copy[other] = copy[other], copy[index]
	end
	return copy
end

-- Per-template kill lines of a killCount floor, every progressStep and at the goal
local function countTemplateKill(instance: Instance, floor: number, templateId: number)
	local rule = floors.floor[floor]
	for _, mob in rule.mobs do
		if mob.id == templateId then
			local own = floorState(instance, floor)
			own.kills = own.kills or {}
			local kills = (own.kills[templateId] or 0) + 1
			own.kills[templateId] = kills
			if kills <= rule.goal and (kills % rule.progressStep == 0 or kills == rule.goal) then
				instance:message(0, string.format(rule.progressLine, mob.name, kills, rule.goal))
			end
			return
		end
	end
end

-- 36F --------------------------------------------------------------------------

local function rollPassword(own: { [string]: any })
	local rule = floors.floor[kPassword]
	local password: { number } = {}
	for index = 1, rule.length do
		password[index] = math.random(1, #rule.mushrooms)
	end
	own.password = password
	own.round = rule.firstRound
	own.hits = 0
	own.heard = false
	own.playing = false
end

local function startPassword(instance: Instance)
	rollPassword(floorState(instance, kPassword))
end

local function playPassword(instance: Instance)
	local own = floorState(instance, kPassword)
	if own.playing or own.password == nil then
		return
	end
	own.playing = true
	own.note = 0
	own.hits = 0
	instance:setTimer(timerName(kPassword, "note"), floors.floor[kPassword].noteSeconds)
end

local function playNote(instance: Instance)
	local rule = floors.floor[kPassword]
	local own = floorState(instance, kPassword)
	if not own.playing then
		return
	end
	own.note += 1
	local fieldId = theSeed.fieldOf(kPassword)
	if own.note > own.round then
		own.playing = false
		own.heard = true
		notice(instance, kPassword, rule.hitLine)
		return
	end
	local mushroom = own.password[own.note]
	instance:fieldEffect(fieldId, "screen", rule.effects[mushroom])
	instance:fieldEffect(fieldId, "sound", rule.voices[mushroom])
	instance:setTimer(timerName(kPassword, "note"), rule.noteSeconds)
end

local function hitMushroom(instance: Instance, templateId: number, characterId: number)
	local rule = floors.floor[kPassword]
	local mushroom = table.find(rule.mushrooms, templateId)
	if mushroom == nil then
		return
	end
	local own = floorState(instance, kPassword)
	if own.playing then
		return
	end
	local fieldId = theSeed.fieldOf(kPassword)
	instance:fieldEffect(fieldId, "sound", rule.voices[mushroom])
	if not own.heard then
		instance:message(characterId, rule.notHeardLine)
		return
	end
	if own.password[own.hits + 1] ~= mushroom then
		rollPassword(own)
		notice(instance, kPassword, rule.wrongLine)
		return
	end
	own.hits += 1
	instance:message(0, string.format(rule.rightLine, own.hits, own.round))
	if own.hits < own.round then
		return
	end
	own.heard = false
	if own.round >= rule.length then
		notice(instance, kPassword, rule.doneLine)
		instance:clearStage()
		return
	end
	own.round += 1
	own.hits = 0
	notice(instance, kPassword, rule.roundDoneLine)
end

-- stage36npc: Secreta plays the current part of the password
function floors.secreta(npc: Npc, user: User)
	local rule = floors.floor[kPassword]
	local own, run = runFloor(user, kPassword)
	if own == nil or run == nil then
		npc:sayOk(rule.greetLine)
		return
	end
	if runCleared(run, kPassword) then
		npc:sayOk(rule.clearedLine)
		return
	end
	if own.playing then
		npc:sayOk(rule.playingLine)
		return
	end
	npc:sayOk(string.format(rule.roundLine, own.round or rule.firstRound))
	run:signal("password")
end

-- 38F --------------------------------------------------------------------------

local function showTarget(instance: Instance, line: string)
	local rule = floors.floor[kDarkEnergy]
	local own = floorState(instance, kDarkEnergy)
	local mob = rule.mobs[own.target]
	instance:fieldEffect(theSeed.fieldOf(kDarkEnergy), "screen", mob.effect)
	notice(instance, kDarkEnergy, string.format(line, mob.name))
end

local function moveTarget(instance: Instance)
	local rule = floors.floor[kDarkEnergy]
	local own = floorState(instance, kDarkEnergy)
	local target = math.random(1, #rule.mobs)
	if own.target ~= nil then
		target = math.random(1, #rule.mobs - 1)
		if target >= own.target then
			target += 1
		end
	end
	own.target = target
	showTarget(instance, rule.targetLine)
	instance:setTimer(timerName(kDarkEnergy, "target"), rule.changeSeconds)
end

local function startHunt(instance: Instance)
	local own = floorState(instance, kDarkEnergy)
	if own.hunting then
		return
	end
	own.hunting = true
	own.energy = 0
	moveTarget(instance)
end

local function darkEnergyKill(instance: Instance, templateId: number)
	local rule = floors.floor[kDarkEnergy]
	local own = floorState(instance, kDarkEnergy)
	if not own.hunting or rule.mobs[own.target].id ~= templateId then
		return
	end
	own.energy += rule.perKill
	if own.energy % rule.progressStep == 0 or own.energy >= rule.goal then
		instance:message(0, string.format(rule.progressLine, math.min(own.energy, rule.goal), rule.goal))
	end
	if own.energy >= rule.goal then
		notice(instance, kDarkEnergy, rule.doneLine)
		instance:clearStage()
	end
end

-- stage38npc: the explorer starts the hunt and names the marked monster
function floors.darkEnergyExplorer(npc: Npc, user: User)
	local rule = floors.floor[kDarkEnergy]
	local own, run = runFloor(user, kDarkEnergy)
	if own == nil or run == nil then
		npc:sayOk(rule.introLine)
		return
	end
	if runCleared(run, kDarkEnergy) then
		npc:sayOk(rule.doneLine)
		return
	end
	if own.hunting and own.target ~= nil then
		npc:sayOk(string.format(rule.huntLine, rule.mobs[own.target].name))
		return
	end
	npc:sayOk(rule.introLine)
	run:signal("hunt")
end

-- 39F --------------------------------------------------------------------------

local function playerOf(own: { [string]: any }, characterId: number): { [string]: any }
	own.players = own.players or {}
	local player = own.players[characterId]
	if player == nil then
		player = {}
		own.players[characterId] = player
	end
	return player
end

local function nextQuizQuestion(player: { [string]: any }): Question
	local pool = floors.floor[kQuiz].pool
	player.asked = player.asked or {}
	if #player.asked >= #pool then
		player.asked = {}
	end
	local index = math.random(1, #pool)
	while table.find(player.asked, index) ~= nil do
		index = index % #pool + 1
	end
	table.insert(player.asked, index)
	return pool[index]
end

local function quizText(question: Question): string
	local text = question.text
	if string.sub(text, 1, 4) == "What" or string.sub(text, 1, 3) == "Who" then
		return text
	end
	return floors.floor[kQuiz].whoseLine .. text
end

-- stage39npc: one question after another until the streak reaches 10 or breaks
function floors.quizMaster(npc: Npc, user: User)
	local rule = floors.floor[kQuiz]
	local own, run = runFloor(user, kQuiz)
	if own == nil or run == nil then
		npc:sayOk(rule.askLine)
		return
	end
	if runCleared(run, kQuiz) then
		npc:sayOk(rule.clearedLine)
		return
	end
	if not npc:askYesNo(rule.askLine) then
		npc:sayOk(rule.laterLine)
		return
	end
	local player = playerOf(own, user.id)
	player.streak = player.streak or 0
	player.mistakes = player.mistakes or 0
	while true do
		local question = nextQuizQuestion(player)
		local order = shuffled({ 1, 2, 3 })
		local options: { string } = {}
		for slot, option in order do
			options[slot] = question.options[option]
		end
		local choice = npc:askMenu(quizText(question), options) + 1
		if runCleared(run, kQuiz) then
			npc:sayOk(rule.clearedLine)
			return
		end
		if order[choice] == question.answer then
			player.streak += 1
			if player.streak >= rule.goal then
				run:clearStage()
				npc:sayOk(rule.doneLine)
				return
			end
			npc:sayNext(string.format(rule.rightLine, player.streak))
		else
			player.mistakes += 1
			if player.mistakes > rule.forgiven then
				player.streak = 0
				player.mistakes = 0
				npc:sayOk(rule.resetLine)
				return
			end
			npc:sayNext(rule.forgivenLine)
		end
	end
end

-- 40F --------------------------------------------------------------------------

local function startScarecrow(instance: Instance)
	local rule = floors.floor[kScarecrow]
	local field = fieldOf(instance, kScarecrow)
	if field == nil then
		return
	end
	field:removeMobs(rule.clone)
	field:removeMobs(rule.guardian)
	floorState(instance, kScarecrow).guardian = field:spawnMobs(rule.guardian, rule.at.x, rule.at.y)[1]
end

-- 41F / 44F ---------------------------------------------------------------------

local function startJump(instance: Instance, floor: number)
	local field = fieldOf(instance, floor)
	if field ~= nil then
		field:witchtowerScore(floors.floor[floor].score)
	end
	instance:openPortal(theSeed.fieldOf(floor), "out00")
end

-- 42F --------------------------------------------------------------------------

local function rainRocks(instance: Instance)
	local rule = floors.floor[kBeetles]
	local atoms = {}
	for index = 1, rule.rocksPerWave do
		local rock = rule.rocks[math.random(1, #rule.rocks)]
		atoms[index] = {
			type = rock.type,
			x = math.random(rule.minX, rule.maxX),
			y = rule.skyY,
			speed = rule.speed,
			speedFactor = rule.speedFactor,
			radius = rock.radius,
			damagePercent = rule.damagePercent,
			delay = math.random(0, rule.staggerMs),
			distance = rule.fallDistance,
			angle = rule.straightDown,
		}
	end
	instance:createObstacleAtoms(theSeed.fieldOf(kBeetles), atoms)
	instance:setTimer(timerName(kBeetles, "rain"), rule.rainSeconds)
end

local function startRain(instance: Instance)
	local own = floorState(instance, kBeetles)
	if own.raining or stateOf(instance).cleared[kBeetles] then
		return
	end
	own.raining = true
	notice(instance, kBeetles, floors.floor[kBeetles].rainLine)
	rainRocks(instance)
end

-- stageEnter_42SetObstacle: the field's first entrant starts the falling rocks
function floors.setObstacle(user: User)
	local own, run = runFloor(user, kBeetles)
	if own ~= nil and run ~= nil and not own.raining then
		run:signal("obstacle")
	end
end

-- stage42trap: the bottom right of the floor drops the climber back to in00
function floors.beetleTrap(user: User)
	local rule = floors.floor[kBeetles]
	user:message(rule.trapLine)
	theSeed.teleport(user, rule.start)
end

-- stage42trapNtc: the warning above the drop, once per climber
function floors.beetleTrapNotice(user: User)
	local own = runFloor(user, kBeetles)
	if own == nil then
		return
	end
	own.warned = own.warned or {}
	if own.warned[user.id] then
		return
	end
	own.warned[user.id] = true
	theSeed.say(user, floors.floor[kBeetles].warnLine)
end

-- 43F --------------------------------------------------------------------------

local function spread(value: number, minimum: number): number
	return math.max(minimum, math.floor(value * floors.floor[kRecall].spreadPercent / 100))
end

-- The true value and two wrong ones, all distinct and never below 0
local function numberOptions(value: number, step: number): { number }
	local low = value - step
	if low >= 0 and math.random(0, 1) == 0 then
		return { low, value, value + step }
	end
	return { value, value + step, value + 2 * step }
end

local function timeText(seconds: number): string
	return string.format(floors.floor[kRecall].timeOption, math.floor(seconds / 60), seconds % 60)
end

local function numberQuestion(text: string, value: number, step: number, format: ((number) -> string)?): Question
	local values = shuffled(numberOptions(value, step))
	local options: { string } = {}
	local answer = 1
	for index, option in values do
		options[index] = if format ~= nil then format(option) else tostring(option)
		if option == value then
			answer = index
		end
	end
	return { text = text, options = options, answer = answer }
end

-- Three floors with distinct values of a column; the answer is the floor with the most
local function floorQuestion(text: string, rows: { { [string]: number } }, column: string): Question?
	local picked: { { [string]: number } } = {}
	for _, row in shuffled(rows) do
		local distinct = true
		for _, other in picked do
			if other[column] == row[column] then
				distinct = false
			end
		end
		if distinct then
			table.insert(picked, row)
		end
		if #picked == 3 then
			break
		end
	end
	if #picked < 3 then
		return nil
	end
	local rule = floors.floor[kRecall]
	local options: { string } = {}
	local answer = 1
	for index, row in picked do
		options[index] = string.format(rule.floorOption, row.floor)
		if row[column] > picked[answer][column] then
			answer = index
		end
	end
	return { text = text, options = options, answer = answer }
end

-- Seven questions from this climb's run log, one right answer among three each
local function buildRecall(user: User): { Question }
	local rule = floors.floor[kRecall]
	local rows: { { [string]: number } } = {}
	for floor = rule.lowestFloor, rule.lastAskedFloor do
		if not theSeed.isRest(floor) then
			local row = user.seed:log(floor)
			if row.seconds > 0 or row.kills > 0 then
				table.insert(rows, { floor = floor, seconds = row.seconds, kills = row.kills, deaths = row.deaths })
			end
		end
	end
	if #rows == 0 then
		for floor = kFirstFloor, rule.lastAskedFloor do
			local row = user.seed:log(floor)
			table.insert(rows, { floor = floor, seconds = row.seconds, kills = row.kills, deaths = row.deaths })
		end
	end
	local questions: { Question } = {}
	local longest = floorQuestion(rule.longestLine, rows, "seconds")
	if longest ~= nil then
		table.insert(questions, longest)
	end
	local mostKills = floorQuestion(rule.mostKillsLine, rows, "kills")
	if mostKills ~= nil then
		table.insert(questions, mostKills)
	end
	local pills = user.seed:log(kRecall).pills
	table.insert(questions, numberQuestion(rule.pillsLine, pills, 1))
	local forms = { "kills", "seconds", "deaths" }
	local turn = 0
	while #questions < rule.questions do
		turn += 1
		local row = rows[math.random(1, #rows)]
		local form = forms[(turn - 1) % #forms + 1]
		if form == "kills" then
			table.insert(
				questions,
				numberQuestion(string.format(rule.killsLine, row.floor), row.kills, spread(row.kills, rule.minSpread))
			)
		elseif form == "seconds" then
			table.insert(
				questions,
				numberQuestion(
					string.format(rule.secondsLine, row.floor),
					row.seconds,
					spread(row.seconds, rule.minSecondsSpread),
					timeText
				)
			)
		else
			table.insert(questions, numberQuestion(string.format(rule.deathsLine, row.floor), row.deaths, 1))
		end
	end
	return shuffled(questions)
end

-- stage43npc: Fleta's seven questions, a Jr. Newtie hunt for each wrong answer
function floors.fletaTest(npc: Npc, user: User)
	local rule = floors.floor[kRecall]
	local own, run = runFloor(user, kRecall)
	if own == nil or run == nil then
		npc:sayOk(rule.greetLine)
		return
	end
	if runCleared(run, kRecall) then
		npc:sayOk(rule.clearedLine)
		return
	end
	local player = playerOf(own, user.id)
	if player.task ~= nil and player.taskKills < player.task then
		npc:sayOk(string.format(rule.taskLeftLine, player.task - player.taskKills))
		return
	end
	player.task = nil
	if player.questions == nil then
		player.questions = buildRecall(user)
		player.index = 1
		player.wrong = 0
		npc:sayNext(rule.greetLine)
	end
	while player.index <= #player.questions do
		local question: Question = player.questions[player.index]
		local choice = npc:askMenu(question.text, question.options) + 1
		if runCleared(run, kRecall) then
			npc:sayOk(rule.clearedLine)
			return
		end
		if choice ~= question.answer then
			player.wrong += 1
			if player.wrong >= rule.restartAfter then
				player.questions = nil
				npc:sayOk(rule.restartLine)
				return
			end
			player.task = rule.tasks[player.wrong]
			player.taskKills = 0
			npc:sayOk(string.format(rule.wrongLine, player.task))
			return
		end
		player.index += 1
		if player.index <= #player.questions then
			npc:sayNext(string.format(rule.rightLine, player.index - 1, #player.questions))
		end
	end
	run:clearStage()
	npc:sayOk(rule.doneLine)
end

local function newtieKill(instance: Instance, templateId: number, killerId: number)
	local rule = floors.floor[kRecall]
	if templateId ~= rule.newtie then
		return
	end
	local own = floorState(instance, kRecall)
	local player = own.players ~= nil and own.players[killerId] or nil
	if player == nil or player.task == nil or player.taskKills >= player.task then
		return
	end
	player.taskKills += 1
	instance:message(killerId, string.format(rule.taskLine, player.taskKills, player.task))
	if player.taskKills >= player.task then
		instance:message(killerId, rule.taskDoneLine)
	end
end

-- Hooks ------------------------------------------------------------------------

local starts: { [number]: (Instance) -> () } = {
	[kPassword] = startPassword,
	[kScarecrow] = startScarecrow,
	[kForest] = function(instance: Instance)
		startJump(instance, kForest)
	end,
	[kBeetles] = startRain,
	[kPlayground] = function(instance: Instance)
		startJump(instance, kPlayground)
	end,
}

-- Floors cleared by reaching out00: the first touch clears, the next one goes through
local reachFloors: { [number]: string } = {
	[kForest] = floors.floor[kForest].reachedLine,
	[kPlayground] = floors.floor[kPlayground].reachedLine,
}

-- Timers each floor stops on its clear
local floorTimers: { [number]: { string } } = {
	[kPassword] = { "note" },
	[kDarkEnergy] = { "target" },
	[kBeetles] = { "rain" },
}

local function floorOfStage(stage: number): number
	return kFirstFloor + stage - 1
end

function floors.onStart(instance: Instance)
	stateOf(instance)
end

function floors.onStageEnter(instance: Instance, user: User, stage: number)
	local floor = floorOfStage(stage)
	local state = stateOf(instance)
	local restart = state.started[floor] == true
	state.started[floor] = true
	state.cleared[floor] = nil
	state.floors[floor] = nil
	for _, what in floorTimers[floor] or {} do
		instance:cancelTimer(timerName(floor, what))
	end
	if floor == kBeetles then
		instance:clearObstacleAtoms(theSeed.fieldOf(kBeetles))
	end
	local start = starts[floor]
	if start ~= nil then
		start(instance)
	end
	if restart then
		instance:warpAll(theSeed.fieldOf(floor), kStartPortal)
	end
end

function floors.onStageClear(instance: Instance, stage: number)
	local floor = floorOfStage(stage)
	stateOf(instance).cleared[floor] = true
	for _, what in floorTimers[floor] or {} do
		instance:cancelTimer(timerName(floor, what))
	end
	if floor == kScarecrow then
		instance:removeMobs(theSeed.fieldOf(kScarecrow))
	elseif floor == kBeetles then
		instance:clearObstacleAtoms(theSeed.fieldOf(kBeetles))
	end
end

function floors.onMobDie(
	instance: Instance,
	templateId: number,
	fieldId: number,
	killerId: number,
	mobId: number,
	x: number,
	y: number,
	rewarded: number
)
	local floor = theSeed.floorOf(fieldId)
	if stateOf(instance).cleared[floor] then
		return
	end
	if floor == kScarecrow and templateId == floors.floor[kScarecrow].guardian then
		if floorState(instance, kScarecrow).guardian == mobId then
			notice(instance, kScarecrow, floors.floor[kScarecrow].doneLine)
			instance:clearStage()
		end
		return
	end
	if rewarded ~= 1 then
		return
	end
	if floor == kQuartet or floor == kBeetles then
		countTemplateKill(instance, floor, templateId)
	elseif floor == kDarkEnergy then
		darkEnergyKill(instance, templateId)
	elseif floor == kRecall then
		newtieKill(instance, templateId, killerId)
	end
end

function floors.onReactorHit(
	instance: Instance,
	templateId: number,
	name: string,
	fieldId: number,
	characterId: number,
	state: number
)
	if fieldId == theSeed.fieldOf(kPassword) and not stateOf(instance).cleared[kPassword] then
		hitMushroom(instance, templateId, characterId)
	end
end

function floors.onTimer(instance: Instance, name: string)
	local floorText, what = string.match(name, kTimerPattern)
	local floor = tonumber(floorText)
	if floor == nil or what == nil or stateOf(instance).cleared[floor] then
		return
	end
	if floor == kPassword and what == "note" then
		playNote(instance)
	elseif floor == kDarkEnergy and what == "target" then
		moveTarget(instance)
	elseif floor == kBeetles and what == "rain" then
		rainRocks(instance)
	end
end

function floors.onSignal(instance: Instance, name: string, characterId: number)
	local state = stateOf(instance)
	if name == "password" and not state.cleared[kPassword] then
		playPassword(instance)
	elseif name == "hunt" and not state.cleared[kDarkEnergy] then
		startHunt(instance)
	elseif name == "obstacle" then
		startRain(instance)
	end
end

function floors.exitCheck(instance: Instance, stage: number, characterId: number): string?
	local floor = floorOfStage(stage)
	local line = reachFloors[floor]
	if line == nil or stateOf(instance).cleared[floor] then
		return nil
	end
	instance:clearStage()
	instance:message(characterId, line)
	return "portalClosed"
end

-- stageEnter_<N> of this stretch
function floors.enter(user: User, floor: number)
	if floor >= kFirstFloor and floor <= kLastFloor then
		theSeed.enterFloorOnce(user, floor)
	end
end

return floors
