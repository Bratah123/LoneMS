--!strict
-- The Xenon tutorial: fifteen scenes from the logo to the Secret Plaza, played in five solo parts
local direction = require("lib/direction")

local tutorial = {}

tutorial.job = {
	beginner = 3002,
	first = 3600,
}

local advancedJobs = { 3600, 3610, 3611, 3612 }

tutorial.field = {
	logo = 931060089,
	park = 931050900,
	parkEdge = 931050910,
	sceneChange = 931060080,
	experiment = 931050920,
	yearsLater = 931060081,
	activation = 931050930,
	finalTest = 931050940,
	laboratory = 931050950,
	prison = 931050960,
	corridor = 931050970,
	breakout = 931050980,
	resolve = 931050990,
	controlCircuit = 931060060,
	secretSquare = 931060070,
	secretPlaza = 310010000,
}

local field = tutorial.field

-- Every scene field in play order: the checkpoint is an index into this list
local order = {
	field.logo,
	field.park,
	field.parkEdge,
	field.sceneChange,
	field.experiment,
	field.yearsLater,
	field.activation,
	field.finalTest,
	field.laboratory,
	field.prison,
	field.corridor,
	field.breakout,
	field.resolve,
	field.controlCircuit,
	field.secretSquare,
}

export type Part = {
	event: string,
	returnField: number,
	fields: { number },
}

-- The copied fields of each part, private per user. The shared return field reopens it
tutorial.parts = {
	park = {
		event = "xenon_tutorial_park",
		returnField = field.logo,
		fields = { field.park, field.parkEdge },
	} :: Part,
	lab = {
		event = "xenon_tutorial_lab",
		returnField = field.sceneChange,
		fields = { field.experiment },
	} :: Part,
	awake = {
		event = "xenon_tutorial_awake",
		returnField = field.yearsLater,
		fields = { field.activation, field.finalTest },
	} :: Part,
	escape = {
		event = "xenon_tutorial_escape",
		returnField = field.laboratory,
		fields = { field.prison, field.corridor, field.breakout },
	} :: Part,
	square = {
		event = "xenon_tutorial_square",
		returnField = field.resolve,
		fields = { field.controlCircuit, field.secretSquare },
	} :: Part,
}

local partList: { Part } = {
	tutorial.parts.park,
	tutorial.parts.lab,
	tutorial.parts.awake,
	tutorial.parts.escape,
	tutorial.parts.square,
}

tutorial.npc = {
	childMale = 2159368,
	childFemale = 2159369,
	subjectMale = 2159370,
	subjectFemale = 2159371,
	childClaudine = 2159372,
	childBelle = 2159373,
	childBrighton = 2159374,
	childElex = 2159375,
	youngGelimer = 2159376,
	gelimer = 2159377,
	beryl = 2159378,
	rooD = 2159380,
	rooDSquare = 2159381,
	claudineCaught = 2159382,
	claudine = 2159384,
	belle = 2159385,
	brighton = 2159386,
	checky = 2159387,
	elex = 2159388,
	warningLight = 2159423,
	monitor = 2159424,
	notification = 2159426,
}

local npc = tutorial.npc

tutorial.quest = {
	-- Testing Testing One Two Three: start at the silo node, the hologram kill completes it
	test = 23600,
}

tutorial.mob = {
	-- Fabricated Von Leon: fixedDamage 50,000,000 against 1,000,000,000 HP, 20 Beam Dance hits
	hologram = 9300635,
}

tutorial.item = {
	creationController = 1353000,
	controller = 1353001,
	-- Memory Seeker, the 1st job medal (title quest 32005)
	medal = 1142575,
}

-- QuestEx of 23600 that holds the last scene field reached and the welcome already heard
local checkpointKey = "tuto"
local welcomeKey = "welcome"

local notStarted = 0
local started = 1
local completed = 2
-- game::field::kSharedInstance, the instance id of a field nobody owns
local sharedInstance = 0
local firstJobLevel = 10

local effectPath = "Effect/Direction12.img/effect/tuto/"
local sceneLogo = "Effect/Direction12.img/XenonTutorial/SceneLogo"
-- effect/tuto/xenonLogo plays 4200 ms, then fades out for 2100 ms
local logoMs = 6300
-- effect/tuto/doorOpen holds the closed door for 6600 ms, then opens in 1800 ms
local doorOpenMs = 8400

-- The hologram stands right of the silo's node, inside Beam Dance's reach
local hologramX = 330
local hologramY = 30

local lightTremble = 30
local heavyTremble = 60
local black = 255

local function isAdvancedXenon(user: User): boolean
	return table.find(advancedJobs, user.job) ~= nil
end

local function indexOf(fieldId: number): number
	return table.find(order, fieldId) or 0
end

local function partOf(fieldId: number): Part?
	for _, part in partList do
		if table.find(part.fields, fieldId) ~= nil then
			return part
		end
	end
	return nil
end

local function testQuest(user: User): Quest
	return user:quest(tutorial.quest.test)
end

local function checkpoint(user: User): number
	return tonumber(user:questEx(tutorial.quest.test, checkpointKey)) or 0
end

-- Moves the checkpoint forward only, so a replayed field never rewinds it
local function mark(user: User, fieldId: number)
	if indexOf(fieldId) > indexOf(checkpoint(user)) then
		testQuest(user):setEx(checkpointKey, tostring(fieldId))
	end
end

local function rewind(user: User, fieldId: number)
	testQuest(user):setEx(checkpointKey, tostring(fieldId))
end

local function openPart(user: User, part: Part, fieldId: number?)
	user:createInstance(part.event, fieldId or part.fields[1])
end

-- A finished Xenon goes to the Secret Plaza, anyone else is left alone
local function isTutorialXenon(user: User): boolean
	if user.job == tutorial.job.beginner then
		return true
	end
	if isAdvancedXenon(user) then
		user:warp(field.secretPlaza)
	end
	return false
end

-- A copied scene field: the user plays it inside its part's private copy
function tutorial.enterPart(user: User, fieldId: number): boolean
	if user.fieldId ~= fieldId or not isTutorialXenon(user) then
		return false
	end
	local part = partOf(fieldId)
	if part == nil then
		return false
	end
	if user.instanceId == sharedInstance then
		openPart(user, part, fieldId)
	end
	mark(user, fieldId)
	return true
end

-- A shared return field: its scene plays once, a relog goes on to the field the user had reached
function tutorial.enterReturn(user: User, fieldId: number): boolean
	if user.fieldId ~= fieldId or not isTutorialXenon(user) then
		return false
	end
	local reached = checkpoint(user)
	if indexOf(reached) > indexOf(fieldId) then
		local part = partOf(reached)
		if part == nil then
			user:warp(reached)
		elseif part.returnField == fieldId then
			openPart(user, part, reached)
		else
			user:warp(part.returnField)
		end
	end
	mark(user, fieldId)
	return true
end

-- A locked scene: LP 600 and the LP 599 lock, which every dialog lifts while it is open
local function beginScene(user: User, blackFrame: boolean?)
	direction.begin(user, { lock = false, blackFrame = blackFrame })
	user:setDirectionMode(true)
	user:forcedInput("none")
end

local function talk(user: User, lines: { direction.Line })
	user:setDirectionMode(false)
	direction.talk(user, lines)
	user:setDirectionMode(true)
end

local function monologue(user: User, lines: { string })
	user:setDirectionMode(false)
	for index, text in lines do
		user:monologue(text, index == #lines)
	end
	user:setDirectionMode(true)
end

local function moveOn(user: User, fieldId: number)
	direction.finish(user)
	user:warp(fieldId)
end

local function me(text: string): direction.Line
	return { text = text, player = true }
end

local function by(speaker: number, text: string): direction.Line
	return { text = text, speaker = speaker }
end

local function spawn(user: User, templateId: number, x: number, y: number, facingRight: boolean?): number
	local here = user.field
	local objectId = here:findNpc(templateId)
	if objectId == 0 then
		objectId = here:spawnNpc(templateId, x, y, { flip = facingRight })
	end
	return objectId
end

local function screen(user: User, name: string)
	user:screenEffect(effectPath .. name)
end

local function fadeOut(user: User, ms: number)
	user:blind(true, black, 0, 0, 0, ms)
	user:delay(ms)
end

local function fadeIn(user: User, ms: number)
	user:blind(false, 0, 0, 0, 0, ms)
	user:delay(ms)
end

local function isFemale(user: User): boolean
	return user.gender == 1
end

local function childSelf(user: User): number
	return if isFemale(user) then npc.childFemale else npc.childMale
end

local function subject(user: User): number
	return if isFemale(user) then npc.subjectFemale else npc.subjectMale
end

local function childNoun(user: User): string
	return if isFemale(user) then "girl" else "boy"
end

-- 931060089 Logo (xn_tuto_logo): the Xenon logo, then part 1
function tutorial.logo(user: User)
	if not tutorial.enterReturn(user, field.logo) then
		return
	end
	direction.begin(user)
	user:showReservedEffect(sceneLogo)
	user:delay(logoMs)
	direction.finish(user)
	openPart(user, tutorial.parts.park)
end

-- 931050900 Edelstein Outskirts 1 (xn_tuto_0_0): the M-Forcers game in the park
function tutorial.park(user: User)
	if not tutorial.enterPart(user, field.park) then
		return
	end
	beginScene(user)
	user:setVanish(true)
	local here = user.field
	local child = spawn(user, childSelf(user), 250, -40, true)
	local claudine = spawn(user, npc.childClaudine, 420, -40)
	local belle = spawn(user, npc.childBelle, 500, -40)
	spawn(user, npc.childBrighton, 580, -40)
	spawn(user, npc.childElex, 650, -40)
	user:delay(1000)
	here:npcAction(belle, "happy")
	user:delay(1200)
	talk(user, {
		by(npc.childBrighton, "M-Forcers, assemble! I'm Red again, so nobody argue."),
		by(npc.childClaudine, "You were Red yesterday! Today the leader is whoever catches the villain."),
		by(npc.childElex, "Then who's the villain? I'm not being the villain again."),
		by(childSelf(user), "I'll be the villain! You'll never catch me. Not in a hundred years!"),
	})
	here:npcMove(child, "right", 300, 120)
	here:npcMove(claudine, "right", 200, 80)
	here:npcMove(belle, "right", 200, 80)
	user:delay(1500)
	user:setVanish(false)
	moveOn(user, field.parkEdge)
end

-- 931050910 Edelstein Outskirts 2 (xn_tuto_1_0): Gelimer finds the hiding child
function tutorial.parkEdge(user: User)
	if not tutorial.enterPart(user, field.parkEdge) then
		return
	end
	beginScene(user)
	user:setVanish(true)
	local here = user.field
	local child = spawn(user, childSelf(user), -1150, -40, true)
	user:delay(800)
	local gelimer = spawn(user, npc.youngGelimer, -700, -40)
	here:npcMove(gelimer, "left", 220, 60)
	user:delay(3700)
	talk(user, {
		by(childSelf(user), "Ha, they'll never find me out here. ...Hm? Who are you?"),
		by(npc.youngGelimer, "Someone who admires a quick mind. You outran all of them, didn't you?"),
		by(npc.youngGelimer, "I have a place where clever children become something far greater. Come along."),
	})
	here:npcMove(gelimer, "right", 300, 80)
	here:npcMove(child, "right", 300, 80)
	user:delay(1000)
	fadeOut(user, 1200)
	user:setVanish(false)
	moveOn(user, field.sceneChange)
end

-- 931060080 Scene Change (xn_tuto_2_0): the game that stopped, then part 2
function tutorial.sceneChange(user: User)
	if not tutorial.enterReturn(user, field.sceneChange) then
		return
	end
	beginScene(user)
	monologue(user, {
		"The villain was never caught. The game just stopped.",
		`In Edelstein, a {childNoun(user)} was missing. In a hidden lab, a project had begun.`,
	})
	direction.finish(user)
	openPart(user, tutorial.parts.lab)
end

-- 931050920 Laboratory (xn_tuto_3_0): the Xenoroid project
function tutorial.experiment(user: User)
	if not tutorial.enterPart(user, field.experiment) then
		return
	end
	beginScene(user, true)
	user:setVanish(true)
	spawn(user, subject(user), 0, -20)
	screen(user, "smogStart")
	user:delay(1500)
	screen(user, "smog")
	user:tremble(false, 0, lightTremble)
	user:delay(1000)
	monologue(user, {
		"Gelimer: Fuse the frame. Then overwrite the memories, all of them.",
		"Gelimer: Feelings are noise. A perfect being runs on logic alone.",
		"Gelimer: Our backers are paying for a weapon. They will get one.",
	})
	screen(user, "laser")
	user:tremble(true, 0, heavyTremble)
	user:delay(2000)
	screen(user, "smogEnd")
	fadeOut(user, 1500)
	user:setVanish(false)
	moveOn(user, field.yearsLater)
end

-- 931060081 (xn_tuto_4_0): years later, then part 3
function tutorial.yearsLater(user: User)
	if not tutorial.enterReturn(user, field.yearsLater) then
		return
	end
	beginScene(user)
	monologue(user, {
		"Years go by.",
		`The project is finished. It calls itself {user.name}, because it was told to.`,
	})
	direction.finish(user)
	openPart(user, tutorial.parts.awake)
end

-- 931050930 Laboratory (xn_tuto_5_0): the Xenon comes online
function tutorial.activation(user: User)
	if not tutorial.enterPart(user, field.activation) then
		return
	end
	if user:questState(tutorial.quest.test) ~= notStarted then
		user:warp(field.finalTest)
	end
	beginScene(user)
	local here = user.field
	local monitor = here:findNpc(npc.monitor)
	local warningLight = here:findNpc(npc.warningLight)
	local notification = here:findNpc(npc.notification)
	here:npcAction(monitor, "condition1", 30000)
	here:npcAction(warningLight, "condition1", 30000)
	here:npcShow(notification, true, false)
	user:delay(1000)
	talk(user, {
		by(npc.beryl, `Unit {user.name} is online. Father wants the final test run now.`),
		me("Understood."),
		by(npc.beryl, "Don't make Father wait. And don't embarrass the rest of us."),
		by(npc.rooD, "(quietly) Hey. Before you go... does anything feel strange today? Anything at all?"),
		me("Strange is not a reading I can give you, Roo-D."),
		by(npc.rooD, "...Right. Of course. Your power supply is set. Good luck in there."),
	})
	here:npcResetAction(monitor)
	here:npcResetAction(warningLight)
	here:npcShow(notification, false, false)
	moveOn(user, field.finalTest)
end

local function spawnHologram(user: User)
	local here = user.field
	if here:mobCount(tutorial.mob.hologram) == 0 then
		here:spawnMobs(tutorial.mob.hologram, hologramX, hologramY)
	end
end

local function fightHint(user: User)
	direction.talk(user, { me("#b(Hold the attack key to cut the hologram down with Beam Dance.)#k") })
end

-- 931050940 Silo (xn_tuto_6_0): the walk to the test, or the hologram again after a relog
function tutorial.finalTest(user: User)
	if not tutorial.enterPart(user, field.finalTest) then
		return
	end
	local test = testQuest(user)
	if test.state == completed or (test.state == started and test:canComplete()) then
		user:warp(field.laboratory)
	end
	if test.state == started then
		spawnHologram(user)
		fightHint(user)
		return
	end
	beginScene(user)
	direction.walkTo(user, "right")
end

-- Node 0 of 931050940 (xn_tuto_6_1): 23600 starts, the hologram appears and the user is freed
function tutorial.finalTestNode(user: User)
	if user.fieldId ~= field.finalTest or user.job ~= tutorial.job.beginner then
		direction.finish(user)
		return
	end
	user:forcedInput("none")
	monologue(user, {
		"Gelimer: Final test. A hologram of Von Leon, at full strength.",
		"Gelimer: Destroy it. Use the blades.",
	})
	local test = testQuest(user)
	if test.state == notStarted and not test:start() then
		test:forceStart()
	end
	spawnHologram(user)
	direction.finish(user)
	fightHint(user)
end

-- q23600e: completing from the quest window leaves the silo the same way the kill does
function tutorial.testPassed(user: User, quest: Quest)
	if user.fieldId == field.finalTest and quest.state == started and quest:canComplete() then
		user:warp(field.laboratory)
	end
end

-- 931050950 Laboratory (xn_tuto_7_0): 23600 completes here, then the walk to the exit
function tutorial.laboratory(user: User)
	if user.fieldId ~= field.laboratory or not isTutorialXenon(user) then
		return
	end
	local test = testQuest(user)
	local passedNow = false
	if test.state ~= completed then
		if test.state ~= started or not test:canComplete() then
			rewind(user, field.finalTest)
			user:warp(field.yearsLater)
		end
		if not test:complete() then
			log(`[Xenon] character {user.id} could not complete quest {tutorial.quest.test}`)
			rewind(user, field.finalTest)
			user:warp(field.yearsLater)
		end
		passedNow = true
	end
	if not tutorial.enterReturn(user, field.laboratory) then
		return
	end
	beginScene(user)
	if passedNow then
		monologue(user, { "Gelimer: Flawless. This is what years of work look like. Return to the lab." })
	end
	direction.walkTo(user, "right")
end

-- Node 0 of 931050950 (xn_tuto_7_1): intruders and the cage, then part 4
function tutorial.laboratoryNode(user: User)
	if user.fieldId ~= field.laboratory or user.job ~= tutorial.job.beginner
		or user:questState(tutorial.quest.test) ~= completed then
		direction.finish(user)
		return
	end
	user:forcedInput("none")
	user:tremble(true, 0, heavyTremble)
	monologue(user, {
		"Gelimer: Intruders in the lower wing. Three of them. Resistance rats.",
		"Three faces on the monitor. A girl shoves the other two out of the way.",
		"A cage slams down on her. Why does that make my chest hurt?",
		`Gelimer: {user.name}. The girl is in cell three. Guard her. Nobody goes in or out.`,
	})
	direction.finish(user)
	openPart(user, tutorial.parts.escape)
end

-- 931050960 Prison (xn_tuto_8_0): Roo-D waits by the cell
function tutorial.prison(user: User)
	if not tutorial.enterPart(user, field.prison) then
		return
	end
	beginScene(user)
	spawn(user, npc.rooD, 420, 180)
	direction.walkTo(user, "right")
end

local function prisonScene(user: User): boolean
	if user.fieldId == field.prison and user.job == tutorial.job.beginner then
		return true
	end
	direction.finish(user)
	return false
end

-- Node 0 of 931050960 (xn_tuto_8_1): Claudine's dagger and the first memory
function tutorial.prisonDagger(user: User)
	if not prisonScene(user) then
		return
	end
	user:forcedInput("none")
	talk(user, {
		by(npc.rooD, `{user.name}, wait. I took this off her before Father's men did. It's her dagger.`),
		by(npc.rooD, "Hold it. Just hold it, and tell me you don't remember anything."),
	})
	screen(user, "memory/0")
	user:delay(2000)
	monologue(user, { 'A park. Kids in paper masks. "Whoever catches the villain is the leader."' })
	direction.walkTo(user, "right")
end

-- Node 1 of 931050960 (xn_tuto_8_2): Claudine, the second memory and the open cell
function tutorial.prisonCell(user: User)
	if not prisonScene(user) then
		return
	end
	user:forcedInput("none")
	local here = user.field
	local claudine = here:findNpc(npc.claudine)
	if claudine ~= 0 then
		here:npcFlip(claudine, "left")
	end
	screen(user, "memory/1")
	user:delay(2000)
	talk(user, {
		by(npc.claudine, "So Gelimer sends his toy to watch me. Go on, report that I'm still here."),
		me("You played a game in a park once. Someone ran off and was never caught."),
		by(npc.claudine, "...How do you know that? Nobody knows that but us. Who ARE you?"),
		by(npc.rooD, "No time! Father is coming back, and the next wipe takes what's left. We go now!"),
		me("Then we go. Stand back from the door."),
	})
	if claudine ~= 0 then
		user:showDirectionEffect(effectPath .. "doorOpen", 0, 0, 0, { npc = claudine })
		user:delay(doorOpenMs)
	end
	moveOn(user, field.corridor)
end

-- 931050970 Corridor (xn_tuto_9_0): no scene, the lift portal at the far end
function tutorial.corridor(user: User)
	if not tutorial.enterPart(user, field.corridor) then
		return
	end
	user:speaker(npc.rooD):sayOk("I shut the guard robots down. The lift at the end goes up to the silo. Press up when you reach it!")
end

-- Portal tuto00 of 931050970: the lift up to the silo
function tutorial.takeLift(user: User)
	if user.fieldId ~= field.corridor or user.job ~= tutorial.job.beginner then
		return
	end
	user:warp(field.breakout)
end

-- 931050980 Silo (xn_tuto_10_0): Beryl stands in the way
function tutorial.breakout(user: User)
	if not tutorial.enterPart(user, field.breakout) then
		return
	end
	beginScene(user)
	local here = user.field
	spawn(user, npc.claudine, -1060, 0, true)
	spawn(user, npc.rooD, -1110, 0, true)
	local beryl = spawn(user, npc.beryl, -650, 0)
	user:delay(800)
	talk(user, {
		by(npc.beryl, "I knew it. The perfect unit, walking a prisoner out. Father will be so disappointed."),
		me("Move, Beryl. I don't want to fight you."),
		by(npc.beryl, "Want? Units don't want things. That's your defect talking. I'll fix it for him."),
	})
	user:tremble(true, 0, heavyTremble)
	screen(user, "laser")
	here:npcAction(beryl, "move")
	user:delay(1500)
	fadeOut(user, 600)
	here:removeNpc(beryl)
	fadeIn(user, 600)
	talk(user, { by(npc.claudine, "You beat her... You really are on our side. Keep going!") })
	moveOn(user, field.resolve)
end

-- 931050990 Video (xn_tuto_11_0): the Xenon's resolve, then part 5
function tutorial.resolve(user: User)
	if not tutorial.enterReturn(user, field.resolve) then
		return
	end
	beginScene(user)
	monologue(user, {
		"I want to know who I was.",
		"I want my memories back.",
	})
	direction.finish(user)
	openPart(user, tutorial.parts.square)
end

-- 931060060 Silo (xn_tuto_12_0): the control circuit fails
function tutorial.controlCircuit(user: User)
	if not tutorial.enterPart(user, field.controlCircuit) then
		return
	end
	beginScene(user)
	local here = user.field
	-- Map.wz forceFadeInTime 4200 fades the field in first
	user:delay(2000)
	local gelimer = here:findNpc(npc.gelimer)
	local claudine = spawn(user, npc.claudineCaught, -840, 0)
	spawn(user, npc.rooD, -1000, 0, true)
	here:npcAction(gelimer, "smirk")
	talk(user, {
		by(npc.gelimer, "Did you think I'd build a weapon without a leash? Control circuit: engage."),
		me("...I can't... move..."),
		by(npc.gelimer, `Good. Now bring the girl back to her cell, {user.name}.`),
	})
	here:npcAction(claudine, "catched", 10000)
	user:tremble(false, 0, lightTremble)
	user:delay(1500)
	talk(user, {
		me("No."),
		by(npc.gelimer, 'That\'s impossible. The circuit doesn\'t allow "no."'),
		me("Then your circuit is wrong."),
	})
	user:tremble(true, 0, heavyTremble)
	here:npcResetAction(claudine)
	fadeOut(user, 400)
	fadeIn(user, 400)
	talk(user, {
		by(npc.claudineCaught, "That's the signal, the others are here! Run for the exit!"),
		by(npc.gelimer, "Run, then. Everything I made, I can find again."),
	})
	here:npcMove(gelimer, "right", 400, 120)
	fadeOut(user, 1500)
	moveOn(user, field.secretSquare)
end

-- Levels up one level at a time, as EXP would, so each level gives its AP, HP and MP
local function growTo(user: User, level: number)
	while user.level < level do
		local need = user:expToLevel(user.level + 1)
		if need <= 0 or not user:gainExp(need, false) then
			return
		end
	end
end

local beamDance = 30021238
tutorial.tutorialSkills = { beamDance }

function tutorial.forgetTutorialSkills(user: User)
	for _, skill in tutorial.tutorialSkills do
		if user:skillLevel(skill) > 0 then
			user:resetFuncKey(skill)
			user:removeSkill(skill)
		end
	end
end

export type FirstJobResult = "advanced" | "full" | "failed"

-- Level 10, job 3600, the 1st job controller in place of the creation one, and the medal
function tutorial.firstJob(user: User): FirstJobResult
	local medal = tutorial.item.medal
	local gifts: { [number]: number } = {}
	if not user:hasItem(medal) and not user:isWearing(medal) then
		gifts[medal] = 1
	end
	if next(gifts) ~= nil and not user:canExchange(gifts) then
		return "full"
	end
	growTo(user, firstJobLevel)
	if not user:setJob(tutorial.job.first) then
		log(`[Xenon] character {user.id} could not become job {tutorial.job.first}`)
		return "failed"
	end
	local controller = tutorial.item.controller
	if
		not user:isWearing(controller)
		and not user:wearNewEquip(controller)
		and not user:exchange({ [controller] = 1 })
	then
		log(`[Xenon] character {user.id} got no controller {controller}`)
	end
	if user:hasItem(tutorial.item.creationController) then
		user:removeItem(tutorial.item.creationController)
	end
	tutorial.forgetTutorialSkills(user)
	if next(gifts) ~= nil then
		user:exchange(gifts)
	end
	user:gainHp(user.maxHp)
	user:gainMp(user.maxMp)
	return "advanced"
end

-- 931060070 Secret Square (xn_tuto_13_0): the Resistance takes the Xenon in, then the 1st job
function tutorial.secretSquare(user: User)
	if not tutorial.enterPart(user, field.secretSquare) then
		return
	end
	beginScene(user)
	if user:questEx(tutorial.quest.test, welcomeKey) ~= "1" then
		talk(user, {
			by(npc.checky, "Hold it. A Black Wings machine walks into our base and we just say hello?"),
			by(npc.brighton, "Agreed. That thing could be broadcasting our location right now."),
			by(npc.rooDSquare, "It can be. There's a control circuit in him. I can take it out, here, now."),
			by(npc.rooDSquare, `But {user.name}... it's wired into everything. It might nearly kill you.`),
			me("Do it. I'm not putting these people in danger."),
		})
		screen(user, "laser")
		user:tremble(true, 0, heavyTremble)
		user:blind(true, black, 0, 0, 0, 800)
		user:delay(1200)
		fadeIn(user, 800)
		talk(user, {
			by(npc.rooDSquare, "Done. You're weaker for now... but you're nobody's puppet anymore."),
			by(npc.claudine, `Then it's settled. Welcome to the Resistance, {user.name}.`),
			by(npc.claudine, "You'll want to know about the Black Wings. They're who paid Gelimer for you."),
			me("Black Wings? I've never heard of them."),
			by(npc.claudine, "Then you'll learn fast. We'll start you off in the Secret Plaza."),
		})
		testQuest(user):setEx(welcomeKey, "1")
	end
	local result = tutorial.firstJob(user)
	if result == "full" then
		talk(user, { by(npc.checky, "Your gear bag is full. Clear a slot in your Equip tab, then log in again to finish here.") })
		direction.finish(user)
		return
	end
	if result == "failed" then
		direction.finish(user)
		return
	end
	talk(user, { by(npc.checky, "Fine. If you're with us, you fight like us. Take this controller and keep it charged.") })
	moveOn(user, field.secretPlaza)
end

return tutorial
