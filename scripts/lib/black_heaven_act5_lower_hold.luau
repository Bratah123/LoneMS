--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act5_lower_common")

local F = common.field
local N = common.npc
local Q = common.quest
local I = common.item
local S = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	reactor = {} :: { [string]: (User, Reactor) -> () },
	hooks = {} :: { [string]: core.Hooks },
}

local deepHoldFloorY = 9
local roomFloorY = 11
local siegeSeconds = 30
local puzzleOpenDelaySeconds = 2
local pulverizerDropMs = 3000
local fallStillMs = 2000
local landingMs = 1500
local buttonPressMs = 700
local doorOpenMs = 1200
local orchidWalkMs = 1800

type Round = {
	machine: number,
	pipes: number,
	piece: number,
	pieces: number,
	button: number,
	room: number,
	hunt: number,
	back: number,
	puzzle: number,
	door: number,
	corridor: number,
	nextChapter: string,
	solvedKey: string,
}

local rounds: { Round } = {
	{
		machine = Q.machine1,
		pipes = Q.pipes1,
		piece = I.pipePiece1,
		pieces = 3,
		button = Q.button2,
		room = F.roomTwo,
		hunt = F.roomTwoHunt,
		back = F.roomTwoBack,
		puzzle = F.roomTwoPuzzle,
		door = F.roomTwoDoor,
		corridor = F.corridorTwo,
		nextChapter = "hold2",
		solvedKey = "solvedTwo",
	},
	{
		machine = Q.machine2,
		pipes = Q.pipes2,
		piece = I.pipePiece2,
		pieces = 4,
		button = Q.button3,
		room = F.roomThree,
		hunt = F.roomThreeHunt,
		back = F.roomThreeBack,
		puzzle = F.roomThreePuzzle,
		door = F.roomThreeDoor,
		corridor = F.corridorThree,
		nextChapter = "hold3",
		solvedKey = "solvedThree",
	},
}

type Puzzle = {
	boxes: { [string]: number },
	lights: { [string]: { string } },
	door: number,
	solvedKey: string,
}

local puzzles: { [number]: Puzzle } = {
	[F.roomTwoPuzzle] = {
		boxes = { box1 = 1, box2 = 0, box3 = 1 },
		lights = { light1 = { "box1" }, light2 = { "box2" }, light3 = { "box3" } },
		door = F.roomTwoDoor,
		solvedKey = "solvedTwo",
	},
	[F.roomThreePuzzle] = {
		boxes = { box1 = 1, box2 = 1, box3 = 0, box4 = 0 },
		lights = { light1 = { "box1", "box2" }, light2 = { "box3" }, light3 = { "box4" } },
		door = F.roomThreeDoor,
		solvedKey = "solvedThree",
	},
}

local graphMaxState = 3
local openTimerPrefix = "open"

local function orchidSays(user: User, face: number, text: string)
	core.say(user, N.orchid, face, text)
end

local function spawnOrchid(user: User, x: number, y: number, flip: boolean?)
	core.spawnNpc(user, N.orchidActor, x, y, flip)
end

local function trustScene(user: User)
	common.talk(user)
	core.spawnNpc(user, N.francis, 620, deepHoldFloorY, true)
	spawnOrchid(user, 760, deepHoldFloorY, true)
	core.say(user, N.francis, 0, "Well, look who crawled all the way down here. Told you the hero would show, Orchid.")
	orchidSays(user, 0, "Don't get the wrong idea. I'm not here for the Alliance. I'm here for my brother.")
	core.say(user, N.francis, 1, "Gelimer has Lotus locked up somewhere near the core. That's where we're all going, right?")
	core.me(user, "Then we want the same thing. For now.")
	core.spawnNpc(user, N.monitor, 420, deepHoldFloorY)
	core.voice(user, "gel/5_2/1")
	core.say(user, N.gelimer, 0, "Hehehe! My little lab rats found each other. How touching. Allow me to give you a proper welcome!")
	core.say(user, N.francis, 2, "That's the Pulverizer! Get back, get back!")
	core.spawnNpc(user, N.fallingPulverizer, 380, deepHoldFloorY)
	common.npcAction(user, N.fallingPulverizer, "drop")
	common.sound(user, "crusherMove")
	user:tremble(true, 0, 3)
	user:delay(pulverizerDropMs)
	orchidSays(user, 2, "The floor! It's giving way!")
	common.markSeen(user, S.trust)
	core.still(user, "fall", fallStillMs)
	user:delay(fallStillMs)
	core.go(user, F.roomOneFall)
end

part.enter["enter_350053000"] = function(user: User, _field: Field)
	if common.questDone(user, Q.button1) then
		user:message("You climb out of the pit. The Deep Hold rooms lie ahead.")
		common.nextAfterGap(user, "hold1")
		return
	end
	if common.seen(user, S.trust) then
		user:message("Drop through the passage on the right to rejoin Orchid.")
		return
	end
	trustScene(user)
end

part.portal["pt_350053000"] = function(user: User, _portal: Portal)
	if not common.seen(user, S.trust) then
		trustScene(user)
		return
	end
	if common.questDone(user, Q.button1) then
		common.next(user, "hold1")
		return
	end
	core.go(user, F.roomOne)
end

part.enter["enter_350053900"] = function(user: User, _field: Field)
	if common.questDone(user, Q.button1) then
		core.go(user, F.roomOneOpen)
		return
	end
	spawnOrchid(user, 120, deepHoldFloorY, true)
	if not common.seen(user, S.roomOneFall) then
		direction.begin(user)
		user:delay(landingMs)
		common.done(user)
		common.talk(user)
		orchidSays(user, 1, "Ugh... Get off me. You're heavier than you look.")
		core.me(user, "Where are we?")
		orchidSays(user, 0, "The Deep Hold. The bottom of Black Heaven's belly. Gelimer dumps whatever he doesn't need down here.")
		orchidSays(user, 3, "Fine. We get out of here together. But don't expect me to hold your hand.")
		common.done(user)
		common.markSeen(user, S.roomOneFall)
	end
	core.go(user, F.roomOne)
end

local function setRoomReactor(user: User, name: string, state: number)
	local reactor = user.field:reactorByName(name)
	if reactor ~= nil and reactor.state ~= state then
		user.field:setReactorState(name, state)
	end
end

local function roomOneButton(user: User)
	if common.questDone(user, Q.button1) then
		core.go(user, F.roomOneOpen)
		return
	end
	common.talk(user)
	common.npcAction(user, N.button, "pushed")
	common.sound(user, "switch_push")
	user:delay(buttonPressMs)
	setRoomReactor(user, "leftL", 1)
	setRoomReactor(user, "eye", 1)
	setRoomReactor(user, "graph", 1)
	setRoomReactor(user, "wall", 1)
	common.sound(user, "door_open")
	user:delay(doorOpenMs)
	orchidSays(user, 0, "There. I'm through. Now come stand on my side and I'll hit the one over here.")
	common.finishQuest(user, Q.button1)
	common.done(user)
	core.go(user, F.roomOneOpen)
end

part.enter["enter_350053920"] = function(user: User, _field: Field)
	if common.questDone(user, Q.button1) then
		core.go(user, F.roomOneOpen)
		return
	end
	core.spawnNpc(user, N.button, -260, deepHoldFloorY)
	spawnOrchid(user, 200, deepHoldFloorY, true)
	core.record(user, Q.button1, "start", "1")
	common.talk(user)
	orchidSays(user, 0, "See the glass? It only opens from a button, and the button's on your side.")
	while not core.ask(user, N.orchid, 3, "Well? Press it. I'm not going to rot down here.") do
		orchidSays(user, 1, "There's no other way out of here. Press the button.")
	end
	common.done(user)
	roomOneButton(user)
end

part.quest[Q.button1] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 or user.fieldId ~= F.roomOne then
			return
		end
		roomOneButton(user)
	end,
}

part.enter["enter_350053940"] = function(user: User, _field: Field)
	if not common.questDone(user, Q.button1) then
		core.go(user, F.roomOne)
		return
	end
	spawnOrchid(user, 520, deepHoldFloorY, true)
	common.talk(user)
	setRoomReactor(user, "wall", 1)
	setRoomReactor(user, "eye", 1)
	orchidSays(user, 1, "Not bad. You might be useful after all.")
	orchidSays(user, 0, "These rooms are all wired the same way. Machines, buttons, glass. Keep up.")
	common.done(user)
	common.next(user, "hold1")
end

local corridorLines: { [string]: string } = {
	pt_350053004_1 = "Orchid: Keep your voice down. The walls here have ears.",
	pt_350053004_2 = "Orchid: My brother used to say I couldn't trust anyone. He was usually right.",
	pt_350053004_3 = "Orchid: The control room is just ahead. Don't touch anything that hums.",
	pt_350053005_1 = "Orchid: Another room, another of Gelimer's toys. Wonderful.",
	pt_350053005_2 = "Orchid: You fight like the Alliance. All heart, no sense.",
	pt_350053005_3 = "Orchid: ...Thanks. For before. Don't make it a thing.",
	pt_350053006_1 = "Orchid: We're close to the core now. I can feel it humming in the floor.",
	pt_350053006_2 = "Orchid: Lotus is somewhere beyond these walls. I just know it.",
	pt_350053006_3 = "Orchid: Stay behind me. I'll check the next room first.",
}

for name, line in corridorLines do
	part.portal[name] = function(user: User, _portal: Portal)
		user:balloonMessage(line, 4)
	end
end

local function roundOf(fieldId: number): Round?
	for _, round in rounds do
		if fieldId == round.room or fieldId == round.hunt or fieldId == round.back or fieldId == round.puzzle or fieldId == round.door or fieldId == round.corridor then
			return round
		end
	end
	return nil
end

local function goToRoom(user: User, round: Round)
	if common.questDone(user, round.button) then
		common.next(user, round.nextChapter)
		return
	end
	if common.questDone(user, round.pipes) then
		if core.flagOf(common.state(user), round.solvedKey) then
			core.go(user, round.door)
		else
			core.go(user, round.puzzle)
		end
		return
	end
	core.go(user, round.room)
end

local function enterCorridor(user: User, round: Round, sceneKey: string, text: string)
	if common.questDone(user, round.button) then
		common.nextAfterGap(user, round.nextChapter)
		return
	end
	if not common.seen(user, sceneKey) then
		common.talk(user)
		orchidSays(user, 0, text)
		common.done(user)
		common.markSeen(user, sceneKey)
	end
	user:message("Follow the corridor to the machine room at the far end.")
end

part.enter["enter_350053004"] = function(user: User, _field: Field)
	enterCorridor(user, rounds[1], S.corridorTwo, "A corridor with a sealed room at the end. Of course. Let's see what Gelimer locked in there.")
end

part.enter["enter_350053005"] = function(user: User, _field: Field)
	enterCorridor(user, rounds[2], S.corridorThree, "Another room, the same as the last. He must have built a whole row of these cages.")
end

local function corridorExit(user: User, portal: Portal)
	local round = roundOf(user.fieldId)
	if round == nil then
		portal:refuse()
		return
	end
	goToRoom(user, round)
end

part.portal["pt_350053004_4"] = corridorExit
part.portal["pt_350053005_4"] = corridorExit

local function startPipeHunt(user: User, round: Round)
	core.record(user, round.pipes, "start", "1")
	local quest = user:quest(round.pipes)
	if quest.state == 0 then
		quest:forceStart()
	end
	user:message(`Climb into the vent at the top and take back {round.pieces} Pipe Pieces from the Repairoids.`)
end

local function machineLines(user: User, round: Round)
	if round.pieces == 3 then
		orchidSays(user, 0, "Three lights, three pipes... and no pipes. Somebody yanked them out.")
		orchidSays(user, 3, "The Repairoids. Those little repair robots hoard every loose part they can carry.")
		orchidSays(user, 0, "Get the pieces back. 3 of them. Their nest is through the vent up top.")
	else
		orchidSays(user, 1, "The same machine. Four pipes this time. And yes, they're missing again.")
		orchidSays(user, 0, "Four pieces. You know where the Repairoids hide. Go.")
	end
end

local function machineScene(user: User, round: Round)
	common.talk(user)
	machineLines(user, round)
	common.done(user)
	startPipeHunt(user, round)
end

local function pipesProgress(user: User, round: Round): string
	return `{math.min(user:itemCount(round.piece), round.pieces)}/{round.pieces}`
end

part.enter["enter_350053100"] = function(user: User, _field: Field)
	local round = rounds[1]
	spawnOrchid(user, 150, roomFloorY, true)
	if common.questDone(user, round.pipes) then
		goToRoom(user, round)
		return
	end
	if user:questState(round.pipes) == 1 then
		user:message(`Climb into the vent at the top left and take back the Pipe Pieces ({pipesProgress(user, round)}).`)
		return
	end
	if common.questDone(user, round.machine) then
		startPipeHunt(user, round)
		return
	end
	common.talk(user)
	orchidSays(user, 3, "Sealed again. Let me take a look at that machine.")
	common.done(user)
	core.record(user, round.machine, "start", "1")
end

local function machineQuest(round: Round): (Npc, User, Quest) -> ()
	return function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		if user.fieldId == round.room and user:questState(round.pipes) == 0 then
			machineScene(user, round)
		end
		common.finishQuest(user, round.machine)
	end
end

part.quest[Q.machine1] = { s = machineQuest(rounds[1]) }
part.quest[Q.machine2] = { s = machineQuest(rounds[2]) }

part.enter["enter_350053400"] = function(user: User, _field: Field)
	local round = rounds[2]
	spawnOrchid(user, 150, roomFloorY, true)
	if common.questDone(user, round.pipes) then
		goToRoom(user, round)
		return
	end
	if user:questState(round.pipes) == 1 then
		user:message(`Climb into the vent at the top right and take back the Pipe Pieces ({pipesProgress(user, round)}).`)
		return
	end
	core.record(user, round.machine, "start", "1")
	machineScene(user, round)
	common.finishQuest(user, round.machine)
end

local function ventToHunt(user: User, round: Round, chaseField: number?)
	local pipes = user:questState(round.pipes)
	if pipes == 2 then
		goToRoom(user, round)
		return
	end
	if pipes == 0 then
		machineScene(user, round)
		common.finishQuest(user, round.machine)
	end
	if chaseField ~= nil and not core.flagOf(common.state(user), "chased") then
		core.go(user, chaseField)
		return
	end
	core.go(user, round.hunt)
end

part.portal["pt_350053100_1"] = function(user: User, _portal: Portal)
	ventToHunt(user, rounds[1], F.roomTwoChase)
end

part.portal["pt_350053400_1"] = function(user: User, _portal: Portal)
	ventToHunt(user, rounds[2], nil)
end

part.portal["pt_350053100_2"] = function(user: User, _portal: Portal)
	core.go(user, F.corridorTwo, "endportal")
end

part.portal["pt_350053400_2"] = function(user: User, _portal: Portal)
	core.go(user, F.corridorThree, "endportal")
end

part.enter["enter_350053150"] = function(user: User, _field: Field)
	user:signalInstance("flag", "chased")
	direction.begin(user)
	user:balloonMessage("There they go! The Repairoids are dragging the pipe pieces into their nest!", 3)
	user:delay(landingMs)
	core.go(user, F.roomTwoHunt)
end

local function enterHunt(user: User, round: Round)
	if common.questDone(user, round.pipes) then
		goToRoom(user, round)
		return
	end
	user:message(`Defeat the Repairoids and take back {round.pieces} Pipe Pieces ({pipesProgress(user, round)}). The vent on the left leads back.`)
end

part.enter["enter_350053200"] = function(user: User, _field: Field)
	enterHunt(user, rounds[1])
end

part.enter["enter_350053450"] = function(user: User, _field: Field)
	enterHunt(user, rounds[2])
end

local function ventBack(user: User, portal: Portal, round: Round)
	if common.questDone(user, round.pipes) or user:itemCount(round.piece) >= round.pieces then
		core.go(user, round.back)
		return
	end
	if core.ask(user, N.orchid, 3, `You only have {pipesProgress(user, round)} Pipe Pieces. Crawl back to Orchid anyway?`) then
		core.go(user, round.room)
		return
	end
	portal:refuse()
end

part.portal["pt_350053200_1"] = function(user: User, portal: Portal)
	ventBack(user, portal, rounds[1])
end

part.portal["pt_350053450_1"] = function(user: User, portal: Portal)
	ventBack(user, portal, rounds[2])
end

local function handIn(user: User, round: Round): boolean
	local quest = user:quest(round.pipes)
	if quest.state == 2 then
		return true
	end
	if quest.state == 0 or user:itemCount(round.piece) < round.pieces then
		user:message(`Orchid needs {round.pieces} Pipe Pieces ({pipesProgress(user, round)}).`)
		return false
	end
	common.talk(user)
	orchidSays(user, 1, "Took you long enough. Hand them over.")
	if not user:removeItem(round.piece, round.pieces) then
		common.done(user)
		user:message("The Pipe Pieces could not be handed over.")
		return false
	end
	quest:forceComplete()
	common.sound(user, "metaldown")
	orchidSays(user, 0, "There. They're in, but they're all twisted the wrong way.")
	orchidSays(user, 3, "Hit the pipe valves until the lights agree with each other. Yellow on the left, blue on top, red on the right.")
	common.done(user)
	return true
end

local function enterBack(user: User, round: Round, orchidX: number)
	spawnOrchid(user, orchidX, roomFloorY, true)
	if handIn(user, round) then
		core.go(user, round.puzzle)
	end
end

part.enter["enter_350053250"] = function(user: User, _field: Field)
	enterBack(user, rounds[1], 300)
end

part.enter["enter_350053500"] = function(user: User, _field: Field)
	enterBack(user, rounds[2], 1500)
end

local function pipesEnd(round: Round): (Npc, User, Quest) -> ()
	return function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId ~= round.back then
			return
		end
		if handIn(user, round) then
			core.go(user, round.puzzle)
		end
	end
end

part.quest[Q.pipes1] = { e = pipesEnd(rounds[1]) }
part.quest[Q.pipes2] = { e = pipesEnd(rounds[2]) }

local function enterPuzzle(user: User, round: Round, orchidX: number)
	spawnOrchid(user, orchidX, roomFloorY, true)
	core.spawnNpc(user, N.puzzleDirections, 420, roomFloorY)
	if not common.questDone(user, round.pipes) then
		core.go(user, round.room)
		return
	end
	if core.flagOf(common.state(user), round.solvedKey) then
		core.go(user, round.door)
		return
	end
	if round.pieces == 3 then
		user:message("Strike the pipe valves until the yellow, blue and red lights all glow.")
	else
		user:message("Four valves this time. Strike them until every light glows.")
	end
end

part.enter["enter_350053300"] = function(user: User, _field: Field)
	enterPuzzle(user, rounds[1], -300)
end

part.enter["enter_350053550"] = function(user: User, _field: Field)
	enterPuzzle(user, rounds[2], 600)
end

local function pressTogether(user: User, round: Round)
	common.talk(user)
	if round.pieces == 3 then
		orchidSays(user, 0, "Two buttons, one door. We press them at the same time. On three.")
	else
		orchidSays(user, 3, "Same trick as before. One... two...")
	end
	common.npcAction(user, N.button, "pushed")
	common.sound(user, "switch_push")
	user:delay(buttonPressMs)
	setRoomReactor(user, "eye", 1)
	setRoomReactor(user, "wall", 1)
	common.sound(user, "door_open")
	user:delay(doorOpenMs)
	if round.pieces == 3 then
		orchidSays(user, 1, "We actually make a decent team. Don't let it go to your head.")
	else
		orchidSays(user, 0, "That's the last of the cages. The way to the core should be just past here.")
	end
	common.done(user)
end

local function enterDoor(user: User, round: Round, buttonX: number, orchidX: number)
	if common.questDone(user, round.button) then
		common.nextAfterGap(user, round.nextChapter)
		return
	end
	core.spawnNpc(user, N.button, buttonX, roomFloorY)
	spawnOrchid(user, orchidX, roomFloorY, true)
	while not core.ask(user, N.orchid, 0, "Two buttons hold this door shut. Ready to press yours with me?") do
		orchidSays(user, 1, "This door won't open from one side. Press your button with me.")
	end
	pressTogether(user, round)
	common.finishQuest(user, round.button)
	common.next(user, round.nextChapter)
end

part.enter["enter_350053350"] = function(user: User, _field: Field)
	enterDoor(user, rounds[1], 1180, 1000)
end

part.enter["enter_350053600"] = function(user: User, _field: Field)
	enterDoor(user, rounds[2], 1960, 1780)
end

local function buttonQuest(round: Round): (Npc, User, Quest) -> ()
	return function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		if user.fieldId ~= round.door then
			common.finishQuest(user, round.button)
			return
		end
		pressTogether(user, round)
		common.finishQuest(user, round.button)
		common.next(user, round.nextChapter)
	end
end

part.quest[Q.button2] = { s = buttonQuest(rounds[1]) }
part.quest[Q.button3] = { s = buttonQuest(rounds[2]) }

local function signalPiece(user: User, _reactor: Reactor)
	user:signalInstance("piece", user.fieldId)
end

part.reactor["BH_Act5EscapePuzzle1"] = signalPiece
part.reactor["BH_Act5EscapePuzzle2"] = signalPiece

local function checkPuzzle(instance: Instance, fieldId: number)
	local puzzle = puzzles[fieldId]
	local state = instance.state
	if puzzle == nil or state[puzzle.solvedKey] == true then
		return
	end
	local right: { [string]: boolean } = {}
	local correct = 0
	local total = 0
	for name, target in puzzle.boxes do
		total += 1
		if common.reactorState(instance, fieldId, name) == target then
			right[name] = true
			correct += 1
		end
	end
	for light, boxes in puzzle.lights do
		local lit = true
		for _, name in boxes do
			if right[name] ~= true then
				lit = false
			end
		end
		common.setReactor(instance, fieldId, light, if lit then 1 else 0)
	end
	common.setReactor(instance, fieldId, "graph", math.min(correct, graphMaxState))
	if correct < total then
		return
	end
	state[puzzle.solvedKey] = true
	common.setReactor(instance, fieldId, "eye", 1)
	common.tell(instance, fieldId, "Every light glows at once. Somewhere a heavy lock clunks open.")
	instance:setTimer(`{openTimerPrefix}{fieldId}`, puzzleOpenDelaySeconds)
end

local function openPuzzleDoor(instance: Instance, name: string)
	for fieldId, puzzle in puzzles do
		if name == `{openTimerPrefix}{fieldId}` then
			for _, id in common.fieldUsers(instance, fieldId) do
				instance:warp(id, puzzle.door, 0)
			end
			return
		end
	end
end

part.hooks.rooms = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		local puzzle = puzzles[fieldId]
		if puzzle ~= nil and instance.state[puzzle.solvedKey] ~= true then
			checkPuzzle(instance, fieldId)
		end
	end,
	onReactorHit = function(instance: Instance, _templateId: number, _name: string, fieldId: number, _characterId: number, _state: number, _x: number, _y: number)
		checkPuzzle(instance, fieldId)
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		if name == "piece" and type(a) == "number" then
			checkPuzzle(instance, a)
		elseif name == "flag" and a == "chased" then
			instance.state.chased = true
		end
	end,
	onTimer = function(instance: Instance, name: string)
		openPuzzleDoor(instance, name)
	end,
}

part.enter["enter_350053006"] = function(user: User, _field: Field)
	if common.questDone(user, common.step.trust) then
		common.nextAfterGap(user, "d3a")
		return
	end
	if not common.seen(user, S.corridorFour) then
		common.talk(user)
		orchidSays(user, 0, "No machine at the end of this one. Just a long way down toward the core.")
		orchidSays(user, 3, "Lotus is close. I can feel it.")
		common.done(user)
		common.markSeen(user, S.corridorFour)
	end
	user:message("Follow the corridor to the end.")
end

local function siegeResume(user: User): number
	local state = common.state(user)
	if core.flagOf(state, "freedTwo") then
		return F.rescue
	end
	if core.flagOf(state, "freedOne") then
		return F.siegeTwo
	end
	if common.seen(user, S.trap) then
		return F.siegeOne
	end
	return F.trap
end

local function corridorFourExit(user: User, _portal: Portal)
	core.go(user, siegeResume(user))
end

part.portal["pt_350053006_4"] = corridorFourExit

part.portal["ReEnter"] = function(user: User, portal: Portal)
	if user.fieldId == F.corridorFour then
		corridorFourExit(user, portal)
		return
	end
	corridorExit(user, portal)
end

part.enter["enter_350053650"] = function(user: User, _field: Field)
	if common.seen(user, S.trap) then
		core.go(user, F.siegeOne)
		return
	end
	spawnOrchid(user, 1880, roomFloorY, false)
	common.talk(user)
	orchidSays(user, 0, "Wait here a second. I'll check what's past the glass.")
	setRoomReactor(user, "wall", 1)
	common.sound(user, "door_open")
	local orchid = user.field:findNpc(N.orchidActor)
	if orchid ~= 0 then
		user.field:npcMove(orchid, "right", 320, 100)
	end
	user:delay(orchidWalkMs)
	setRoomReactor(user, "wall", 0)
	common.sound(user, "door_close")
	core.me(user, "...Orchid? The door just closed.")
	core.voice(user, "orca/5_2/1")
	orchidSays(user, 2, "Sorry, hero. You were a decent pair of hands. But Lotus is mine. Nobody else gets to bring him home.")
	orchidSays(user, 0, "Not the Alliance. Not you. Goodbye.")
	core.removeNpc(user, N.orchidActor)
	common.sound(user, "scanner_alert")
	user:balloonMessage("Androids! They're pouring in from every side!", 3)
	common.done(user)
	common.markSeen(user, S.trap)
	core.go(user, F.siegeOne)
end

local function siegeClock(user: User, deadlineKey: string)
	local state = common.state(user)
	local remaining = siegeSeconds
	if state ~= nil and type(state[deadlineKey]) == "number" then
		remaining = math.max(1, state[deadlineKey] - os.time())
	end
	user:showClock(remaining)
	user:message(`Hold out against the androids for {siegeSeconds} seconds!`)
end

part.enter["enter_350053700"] = function(user: User, _field: Field)
	siegeClock(user, "siegeOneDeadline")
end

part.enter["enter_350053800"] = function(user: User, _field: Field)
	siegeClock(user, "siegeTwoDeadline")
end

part.portal["pt_350053650_1"] = function(user: User, portal: Portal)
	user:message("The androids block the way.")
	portal:refuse()
end

local function breakFree(user: User): boolean
	direction.begin(user)
	user:showAvatarOriented("Effect/OnUserEff.img/blackHeaven/prisoned")
	user:balloonMessage("The androids pin you down! Struggle free!", 3)
	user:delay(landingMs)
	common.done(user)
	while not core.input(user, 1) do
		local again = user:speaker(core.checkNpc):askYesNo("You're still pinned down. Struggle again?", { noEsc = true })
		if not again then
			core.go(user, F.corridorFour)
			return false
		end
	end
	direction.begin(user)
	user:showAvatarOriented("Effect/OnUserEff.img/blackHeaven/prisoned_bang")
	common.sound(user, "explosion1")
	user:delay(landingMs)
	common.done(user)
	return true
end

part.enter["enter_350053750"] = function(user: User, _field: Field)
	if not breakFree(user) then
		return
	end
	user:signalInstance("flag", "freedOne")
	user:balloonMessage("You tear free... and more of them are coming!", 3)
	core.go(user, F.siegeTwo)
end

local rescueX = 2600

local function spawnAlliance(user: User)
	core.spawnNpc(user, N.neinheartActor, rescueX, roomFloorY, true)
	core.spawnNpc(user, N.claudine, rescueX + 90, roomFloorY, true)
	core.spawnNpc(user, N.athena, rescueX + 180, roomFloorY, true)
	core.spawnNpc(user, N.belle, rescueX + 270, roomFloorY, true)
	core.spawnNpc(user, N.brighton, rescueX + 360, roomFloorY, true)
	core.spawnNpc(user, N.francis, rescueX + 470, roomFloorY, true)
end

local allianceFollowers = { common.follower.belle, common.follower.brighton, common.follower.claudine, common.follower.athena }

local function rescueScene(user: User)
	spawnAlliance(user)
	common.talk(user)
	core.say(user, N.neinheart, 0, `#b{user.name}#k! You're in one piece. Good.`)
	core.say(user, N.francis, 3, "Told you they'd dumped the hero in the Deep Hold. You owe me one. A big one.")
	core.say(user, N.claudine, 1, "Francis came running to us babbling about Gelimer, a Pulverizer and a hole in the floor. For once he was right.")
	core.say(user, N.athena, 0, "Where is the Black Wings girl who was with you?")
	core.me(user, "Orchid left me for the androids. She's going after Lotus alone.")
	core.say(user, N.neinheart, 1, "Then we press on before she does something we all regret. The core lies below D3 and D7.")
	core.say(user, N.belle, 0, "Finally, something worth the trip. Let's go smash some robots.")
	core.say(user, N.brighton, 0, "Try not to blow us all up on the way, Belle.")
	common.done(user)
	core.removeNpc(user, N.neinheartActor)
	core.finishStep(user, common.step.trust, common.units.trust)
	common.escort(user, allianceFollowers)
	common.next(user, "d3a")
end

part.enter["enter_350053850"] = function(user: User, _field: Field)
	if not breakFree(user) then
		return
	end
	user:signalInstance("flag", "freedTwo")
	common.talk(user)
	setRoomReactor(user, "wall", 1)
	common.sound(user, "explosion3")
	user:tremble(true, 0, 2)
	user:delay(doorOpenMs)
	core.say(user, N.belle, 1, "Heads down! Coming through the glass!")
	common.done(user)
	core.go(user, F.rescue)
end

part.enter["enter_350053007"] = function(user: User, _field: Field)
	if common.questDone(user, common.step.trust) then
		common.escort(user, allianceFollowers)
		common.nextAfterGap(user, "d3a")
		return
	end
	rescueScene(user)
end

part.portal["pt_350053007_1"] = function(user: User, _portal: Portal)
	if common.questDone(user, common.step.trust) then
		common.next(user, "d3a")
		return
	end
	rescueScene(user)
end

local siegeTimers: { [string]: { field: number, after: number, deadline: string } } = {
	siegeOne = { field = F.siegeOne, after = F.caughtOne, deadline = "siegeOneDeadline" },
	siegeTwo = { field = F.siegeTwo, after = F.caughtTwo, deadline = "siegeTwoDeadline" },
}

local function stopEmptySieges(instance: Instance)
	for name, siege in siegeTimers do
		if #common.fieldUsers(instance, siege.field) == 0 then
			instance:cancelTimer(name)
			instance.state[siege.deadline] = nil
		end
	end
end

part.hooks.siege = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId == F.corridorFour then
			stopEmptySieges(instance)
			return
		end
		for name, siege in siegeTimers do
			if fieldId == siege.field and instance.state[siege.deadline] == nil then
				instance.state[siege.deadline] = os.time() + siegeSeconds
				instance:setTimer(name, siegeSeconds)
			end
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local siege = siegeTimers[name]
		if siege == nil then
			return
		end
		instance.state[siege.deadline] = nil
		local field = instance:field(siege.field)
		if field == nil then
			return
		end
		for _, entry in field:users() do
			if entry.alive then
				instance:warp(entry.id, siege.after, 0)
			end
		end
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		if name == "flag" and (a == "freedOne" or a == "freedTwo") then
			instance.state[a] = true
		end
	end,
}

return part
