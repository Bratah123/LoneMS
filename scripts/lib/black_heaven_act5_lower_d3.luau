--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act5_lower_common")

local F = common.field
local N = common.npc
local S = common.scene
local M = common.mob

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	reactor = {} :: { [string]: (User, Reactor) -> () },
	hooks = {} :: { [string]: core.Hooks },
}

local liftRideMs = 2500
local doorOpenMs = 1500
local secretPaperMs = 4000
local boardMs = 1200
local driveWallFallbackSeconds = 180
local driveWallTimer = "driveWalls"
local fallbackPortal = "start"

type Cell = { x: number, y: number }

type Zone = {
	key: string,
	hub: number,
	lift: number,
	entry: number,
	step: number,
	units: number,
	sceneKey: string,
	nextChapter: string,
	maze: string,
	cells: { [number]: Cell },
}

local zones: { Zone } = {
	{
		key = "d3a",
		hub = F.d3FirstHub,
		lift = F.d3FirstLift,
		entry = F.d3Climb,
		step = common.step.d3First,
		units = common.units.d3First,
		sceneKey = S.d3First,
		nextChapter = "d3b",
		maze = "D3_Z11",
		cells = {
			[F.d3Drop] = { x = 1, y = 1 },
			[F.d3Climb] = { x = 1, y = 2 },
			[F.d3Steps] = { x = 2, y = 2 },
		},
	},
	{
		key = "d3b",
		hub = F.d3SecondHub,
		lift = F.d3SecondLift,
		entry = F.d3Run,
		step = common.step.d3Second,
		units = common.units.d3Second,
		sceneKey = S.d3Second,
		nextChapter = "d3c",
		maze = "D3_Z38",
		cells = {
			[F.d3Run] = { x = 1, y = 1 },
			[F.d3Crack] = { x = 2, y = 1 },
			[F.d3Fan] = { x = 3, y = 0 },
			[F.d3Stairs] = { x = 3, y = 2 },
		},
	},
	{
		key = "d3c",
		hub = F.d1ThirdHub,
		lift = F.d7Lift,
		entry = F.glassOne,
		step = common.step.d1Third,
		units = common.units.d1Third,
		sceneKey = S.d1Third,
		nextChapter = "d7",
		maze = "D3_Z57",
		cells = {
			[F.glassOne] = { x = 1, y = 2 },
			[F.glassTwo] = { x = 2, y = 2 },
			[F.glassThree] = { x = 3, y = 2 },
			[F.hangar] = { x = 4, y = 2 },
		},
	},
}

local function zoneOf(fieldId: number): Zone?
	local block = fieldId // 1000
	for _, zone in zones do
		if zone.hub // 1000 == block then
			return zone
		end
	end
	return nil
end

local function escortNow(user: User)
	if common.questDone(user, common.quest.lightSwitch) then
		common.escort(user, { common.follower.athena })
	elseif common.seen(user, S.glassStay) then
		common.escort(user, { common.follower.neinheart, common.follower.claudine, common.follower.athena })
	elseif common.questDone(user, common.step.trust) then
		common.escort(user, { common.follower.belle, common.follower.brighton, common.follower.claudine, common.follower.athena })
	end
end

local function showCell(user: User)
	local zone = zoneOf(user.fieldId)
	if zone == nil then
		return
	end
	local cell = zone.cells[user.fieldId]
	if cell ~= nil then
		core.maze(user, zone.maze, cell.x, cell.y)
	end
end

local function forward(user: User, fieldId: number, portal: string?)
	if portal ~= nil then
		user:signalInstance("resume", fieldId, portal)
	else
		user:signalInstance("resume", fieldId)
	end
	core.go(user, fieldId, portal)
end

local zoneIntro: { [string]: { { speaker: number, face: number, text: string } } } = {
	d3a = {
		{ speaker = N.neinheart, face = 0, text = "This is D3. Gelimer's engineers built it to keep intruders out, not in. Expect traps, not soldiers." },
		{ speaker = N.claudine, face = 2, text = "Moving platforms, saw blades, and a shaft that goes straight down. Lovely." },
		{ speaker = N.neinheart, face = 1, text = "Your movement skills won't work in there. The floors scramble them. Climb, jump, and keep your footing." },
	},
	d3b = {
		{ speaker = N.athena, face = 0, text = "Another level of the same madness. Watch the cracked panels, they won't hold your weight for long." },
		{ speaker = N.belle, face = 0, text = "If you fall, just climb back up. That's what I always do." },
	},
	d3c = {
		{ speaker = N.brighton, face = 0, text = "Androids behind every pane of glass on this level. Gelimer's showroom, it looks like." },
		{ speaker = N.claudine, face = 1, text = "Clear them out and the glass comes down with them. I've seen enough of these locks to know." },
	},
}

local function enterHub(user: User, zone: Zone)
	escortNow(user)
	if common.questDone(user, zone.step) then
		common.nextAfterGap(user, zone.nextChapter)
		return
	end
	if not common.seen(user, zone.sceneKey) then
		common.talk(user)
		for _, line in zoneIntro[zone.key] do
			core.say(user, line.speaker, line.face, line.text)
		end
		common.done(user)
		common.markSeen(user, zone.sceneKey)
	end
	user:message("Enter the course through the door on the right.")
end

part.enter["enter_350054000"] = function(user: User, _field: Field)
	enterHub(user, zones[1])
end

part.enter["enter_350055000"] = function(user: User, field: Field)
	if field.id == F.d1ThirdHub then
		enterHub(user, zones[3])
		return
	end
	enterHub(user, zones[2])
end

part.portal["bh_d3_in"] = function(user: User, portal: Portal)
	local zone = zoneOf(user.fieldId)
	if zone == nil then
		portal:refuse()
		return
	end
	local state = common.state(user)
	if state ~= nil and type(state.resumeField) == "number" and zoneOf(state.resumeField) == zone then
		local name = state.resumePortal
		core.go(user, state.resumeField, if type(name) == "string" and name ~= "" then name else nil)
		return
	end
	core.go(user, zone.entry)
end

local backTo: { [number]: { field: number, portal: string } } = {
	[F.d3Climb] = { field = F.d3FirstHub, portal = "in00" },
	[F.d3Run] = { field = F.d3SecondHub, portal = "in00" },
	[F.glassOne] = { field = F.d1ThirdHub, portal = "in00" },
	[F.glassTwo] = { field = F.glassOne, portal = "out00" },
	[F.glassThree] = { field = F.glassTwo, portal = "out00" },
	[F.hangar] = { field = F.glassThree, portal = "out00" },
	[F.drive] = { field = F.hangar, portal = "start" },
}

part.portal["bh_d3_back"] = function(user: User, portal: Portal)
	local back = backTo[user.fieldId]
	if back == nil then
		portal:refuse()
		return
	end
	core.go(user, back.field, back.portal)
end

local unreachableSavePoints: { [number]: { [string]: boolean } } = {
	[F.d3Run] = { pt03 = true },
}

local function isUnreachableSavePoint(fieldId: number, name: string): boolean
	local parked = unreachableSavePoints[fieldId]
	return parked ~= nil and parked[name] == true
end

part.portal["bh_d3_block"] = function(user: User, _portal: Portal)
	local state = common.state(user)
	local saved = if state ~= nil then state[`save{user.fieldId}`] else nil
	if type(saved) == "string" and user:teleport(saved) then
		return
	end
	user:teleport(fallbackPortal)
end

part.portal["bh_d3_savePt"] = function(user: User, portal: Portal)
	local state = common.state(user)
	if state == nil or state[`save{user.fieldId}`] == portal.name or isUnreachableSavePoint(user.fieldId, portal.name) then
		return
	end
	user:signalInstance("save", user.fieldId, portal.name)
end

local vanishingPlatformTouches = {
	"bh_d3_ptDis0",
	"bh_d3_ptDis1",
	"bh_d3_ptDis2",
	"bh_d3_ptDis3",
	"bh_d3_ptDis4",
	"bh_d3_ptDis5",
	"bh_d3_ptDis6",
	"bh_d3_ptDis7",
	"bh_552_dis1",
	"bh_552_dis2",
	"bh_552_dis3",
}

local function touchVanishingPlatform(_user: User, _portal: Portal) end

for _, name in vanishingPlatformTouches do
	part.portal[name] = touchVanishingPlatform
end

local function enterCourse(user: User, text: string)
	escortNow(user)
	showCell(user)
	user:message(text)
end

part.enter["enter_350054100"] = function(user: User, _field: Field)
	if common.seen(user, S.d3Steps) then
		enterCourse(user, "The elevator to the next zone is close. Open the Elevator Entrance.")
		return
	end
	enterCourse(user, "Ride the moving platforms to the top of the shaft. Falling sends you back to your last checkpoint.")
end

part.enter["enter_350054300"] = function(user: User, _field: Field)
	enterCourse(user, "Defeat the androids on each floor to drop the hatch beneath them.")
end

part.enter["enter_350054200"] = function(user: User, _field: Field)
	enterCourse(user, "Cross the platforms quickly. Some of them will not hold your weight for long.")
end

part.portal["bh_541_next1"] = function(user: User, _portal: Portal)
	forward(user, F.d3Drop, nil)
end

part.portal["bh_543_next1"] = function(user: User, _portal: Portal)
	forward(user, F.d3Steps, nil)
end

part.portal["bh_541_next2"] = function(user: User, _portal: Portal)
	core.go(user, F.d3Steps)
end

part.portal["bh_542_next1"] = function(user: User, _portal: Portal)
	common.markSeen(user, S.d3Steps)
	forward(user, F.d3Climb, "hid00")
end

local function finishZone(user: User, zone: Zone, doorTemplate: number)
	if not common.questDone(user, zone.step) then
		common.talk(user)
		common.npcAction(user, doorTemplate, "open")
		common.sound(user, "door_open")
		user:delay(doorOpenMs)
		common.done(user)
		core.finishStep(user, zone.step, zone.units)
	end
	core.go(user, zone.lift)
end

local function zoneExit(user: User): boolean
	local zone = zoneOf(user.fieldId)
	if zone == nil then
		return false
	end
	if user.fieldId == F.d3Climb and not common.seen(user, S.d3Steps) and not common.questDone(user, zone.step) then
		user:message("The elevator has no power yet. Finish the rest of the zone first.")
		return false
	end
	if user.fieldId ~= F.d3Climb and user.fieldId ~= F.d3Stairs then
		return false
	end
	finishZone(user, zone, N.elevatorDoor)
	return true
end

part.portal["bh_d3_out"] = function(user: User, portal: Portal)
	if not zoneExit(user) then
		portal:refuse()
	end
end

part.npc["Npc_1540711"] = function(_npc: Npc, user: User)
	zoneExit(user)
end

local function enterLift(user: User, zone: Zone, text: string)
	direction.begin(user)
	user:delay(liftRideMs)
	common.done(user)
	user:message(text)
	common.next(user, zone.nextChapter)
end

part.enter["enter_350054001"] = function(user: User, _field: Field)
	enterLift(user, zones[1], "The elevator rattles down to the next zone of D3.")
end

part.enter["enter_350055001"] = function(user: User, _field: Field)
	enterLift(user, zones[2], "The elevator groans and sinks deeper into Black Heaven.")
end

part.enter["enter_350056001"] = function(user: User, _field: Field)
	core.go(user, F.d1ThirdHub)
end

part.enter["enter_350055100"] = function(user: User, _field: Field)
	enterCourse(user, "Run the course to the exit on the far right. Falling sends you back to your last checkpoint.")
end

part.enter["enter_350055200"] = function(user: User, _field: Field)
	enterCourse(user, "Cross the cracked panels before they give way, then take either exit on the right.")
end

part.enter["enter_350055300"] = function(user: User, _field: Field)
	enterCourse(user, "Ride the fans up to the top of the shaft. The way out is back where you started.")
end

part.enter["enter_350055400"] = function(user: User, _field: Field)
	enterCourse(user, "Work your way across the platforms before they give way. The elevator waits on the far right.")
end

part.portal["bh_551_out"] = function(user: User, _portal: Portal)
	forward(user, F.d3Crack, nil)
end

local function crackExit(user: User, _portal: Portal)
	forward(user, F.d3Fan, nil)
end

part.portal["bh_552_outup"] = crackExit
part.portal["bh_552_outdown"] = crackExit

part.portal["bh_553_out"] = function(user: User, portal: Portal)
	if not core.flagOf(common.state(user), "fanTop") then
		user:message("You haven't reached the top of the shaft yet.")
		portal:refuse()
		return
	end
	forward(user, F.d3Stairs, nil)
end

part.portal["bh_554_next"] = function(user: User, _portal: Portal)
	core.go(user, F.d3Fan, "next00")
end

local secrets: { [number]: { room: number, paper: number, text: string } } = {
	[F.d3Climb] = { room = F.d3FirstSecret, paper = 1, text = "A research note in Gelimer's cramped hand: 'Subject L. responds to the Wing Master's energy. Increase the dose.'" },
	[F.d3Steps] = { room = F.d3FirstSecret, paper = 2, text = "A Black Wings officer's memo: 'Requisition denied again. The core comes first, says Gelimer. It always does.'" },
	[F.d3Crack] = { room = F.d3SecondSecret, paper = 3, text = "An android log: 'Unit 47 reporting. The glass corridors are sealed. No one gets past D3 alive.'" },
	[F.d3Fan] = { room = F.d3SecondSecret, paper = 4, text = "A Black Wings officer's memo: 'Whoever keeps leaving these doors open, stop. Gelimer is watching.'" },
}

part.npc["Npc_1540743"] = function(_npc: Npc, user: User)
	local secret = secrets[user.fieldId]
	if secret == nil then
		return
	end
	common.talk(user)
	common.npcAction(user, N.hiddenDoor, "open")
	common.sound(user, "door_open")
	user:delay(doorOpenMs)
	core.still(user, `photo{secret.paper}`, secretPaperMs)
	user:delay(secretPaperMs)
	common.done(user)
	user:message(secret.text)
	user:signalInstance("hidden", user.fieldId)
	core.go(user, secret.room)
end

local function enterSecret(user: User)
	user:message("A cramped storeroom behind the hidden door. The papers you found lay scattered on the floor.")
end

part.enter["enter_350054500"] = function(user: User, _field: Field)
	enterSecret(user)
end

part.enter["enter_350055500"] = function(user: User, _field: Field)
	enterSecret(user)
end

local function leaveSecret(user: User, _portal: Portal)
	local state = common.state(user)
	local from = if state ~= nil then state.hiddenFrom else nil
	if type(from) == "number" and secrets[from] ~= nil then
		core.go(user, from, "hidNpc")
		return
	end
	local zone = zoneOf(user.fieldId)
	core.go(user, if zone ~= nil then zone.entry else F.d3FirstHub)
end

part.portal["bh_d3_hid_out1"] = leaveSecret
part.portal["bh_d3_hid_out2"] = leaveSecret

type GlassRoom = {
	next: number,
	spawns: { { mob: number, x: number } },
}

local glassFloorY = 777

local glassRooms: { [number]: GlassRoom } = {
	[F.glassOne] = {
		next = F.glassTwo,
		spawns = {
			{ mob = M.failuroid, x = -3900 },
			{ mob = M.failuroid, x = -3600 },
			{ mob = M.laseroid, x = -3300 },
			{ mob = M.failuroid, x = -3000 },
			{ mob = M.failuroid, x = -2700 },
			{ mob = M.laseroid, x = -2400 },
		},
	},
	[F.glassTwo] = {
		next = F.glassThree,
		spawns = {
			{ mob = M.failuroid, x = -1900 },
			{ mob = M.laseroid, x = -1600 },
			{ mob = M.failuroid, x = -1300 },
			{ mob = M.failuroid, x = -1000 },
			{ mob = M.laseroid, x = -700 },
			{ mob = M.failuroid, x = -400 },
		},
	},
	[F.glassThree] = {
		next = F.hangar,
		spawns = {
			{ mob = M.failuroid, x = -200 },
			{ mob = M.laseroid, x = 150 },
			{ mob = M.failuroid, x = 500 },
			{ mob = M.laseroid, x = 850 },
			{ mob = M.failuroid, x = 1200 },
			{ mob = M.failuroid, x = 1550 },
		},
	},
}

local function glassCleared(state: { [string]: any }?, fieldId: number): boolean
	return core.flagOf(state, `glass{fieldId}`)
end

part.enter["enter_350056100"] = function(user: User, _field: Field)
	enterCourse(user, "Defeat the androids and the glass wall at the far end will come down.")
end

part.enter["enter_350056200"] = function(user: User, _field: Field)
	if not common.seen(user, S.glassStay) then
		common.talk(user)
		core.say(user, N.belle, 0, "More of them coming up behind us! Brighton and I will hold this corridor.")
		core.say(user, N.brighton, 1, "Go on ahead. We'll catch up once we've turned these tin cans into scrap.")
		core.say(user, N.neinheart, 0, "I'll take their place. Keep moving. The core will not wait for us.")
		common.done(user)
		common.markSeen(user, S.glassStay)
		user:removeFollowers()
	end
	enterCourse(user, "Defeat the androids and the glass wall at the far end will come down.")
end

part.enter["enter_350056300"] = function(user: User, _field: Field)
	enterCourse(user, "One more glass room. Clear it out.")
end

part.portal["bh_561_out"] = function(user: User, portal: Portal)
	local room = glassRooms[user.fieldId]
	if room == nil then
		portal:refuse()
		return
	end
	if not glassCleared(common.state(user), user.fieldId) then
		user:message("The glass wall still blocks the way. Defeat the androids first.")
		portal:refuse()
		return
	end
	forward(user, room.next, "start")
end

part.enter["enter_350056400"] = function(user: User, _field: Field)
	escortNow(user)
	showCell(user)
	user:message("A Demolishizer sits parked by the glass. Talk to it to board.")
end

part.npc["georg_space_input2"] = function(_npc: Npc, user: User)
	if user.fieldId ~= F.hangar then
		return
	end
	common.talk(user)
	core.say(user, N.claudine, 3, "Gelimer left one of his Demolishizers parked here. Rude not to borrow it, right?")
	core.say(user, N.athena, 1, "Drive it straight through that glass. Press Ctrl to drill.")
	common.done(user)
	if not user:rideVehicle(common.skill.demolishizer) then
		user:message("The Demolishizer won't start.")
		return
	end
	direction.begin(user)
	user:balloonMessage("The Demolishizer roars to life and smashes through the glass!", 3)
	user.field:removeMobs(M.glassWall)
	common.sound(user, "explosion2")
	user:tremble(true, 0, 2)
	user:delay(boardMs)
	common.done(user)
	forward(user, F.drive, nil)
end

part.enter["enter_350056500"] = function(user: User, _field: Field)
	escortNow(user)
	user:message("Smash through the glass walls and androids with the Demolishizer. Press Ctrl for Drill Rush. The elevator waits at the far right.")
end

local function finishThirdZone(user: User): boolean
	if user.fieldId ~= F.drive then
		return false
	end
	local zone = zones[3]
	if not common.questDone(user, zone.step) then
		common.talk(user)
		common.npcAction(user, N.finalElevatorDoor, "open")
		common.sound(user, "door_open")
		user:delay(doorOpenMs)
		common.done(user)
		core.finishStep(user, zone.step, zone.units)
	end
	user:dismountVehicle()
	common.next(user, zone.nextChapter)
	return true
end

part.npc["Npc_1540710"] = function(_npc: Npc, user: User)
	finishThirdZone(user)
end

part.portal["bh_d3_out_fin"] = function(user: User, portal: Portal)
	if not finishThirdZone(user) then
		portal:refuse()
	end
end

type DropFloor = { tag: string, foothold: number, y: number }

local dropFloors: { DropFloor } = {
	{ tag = "bh_543_1", foothold = 97, y = -2503 },
	{ tag = "bh_543_2", foothold = 98, y = -1501 },
	{ tag = "bh_543_3", foothold = 99, y = -502 },
}
local dropSpawnXs = { -4500, -4200, -3800, -3500 }

local function spawnDropFloor(instance: Instance, floor: number)
	local row = dropFloors[floor]
	if row == nil then
		return
	end
	for _, x in dropSpawnXs do
		instance:spawnMobs(F.d3Drop, M.failuroid, x, row.y, 1)
	end
	instance.state.dropKills = 0
end

local function setupDrop(instance: Instance)
	local field = instance:field(F.d3Drop)
	if field == nil then
		return
	end
	field:setMobRespawn(false)
	local opened = core.numberOf(instance.state, "dropOpened")
	if opened < #dropFloors and instance:mobCount(F.d3Drop) == 0 then
		spawnDropFloor(instance, opened + 1)
	end
end

local function onDropKill(instance: Instance)
	local state = instance.state
	local opened = core.numberOf(state, "dropOpened")
	if opened >= #dropFloors then
		return
	end
	state.dropKills = core.numberOf(state, "dropKills") + 1
	if state.dropKills < #dropSpawnXs then
		return
	end
	local row = dropFloors[opened + 1]
	local field = instance:field(F.d3Drop)
	if field ~= nil then
		field:setTaggedObjectVisible(row.tag, false, true)
		field:setFootholdOff(row.foothold, true)
	end
	state.dropOpened = opened + 1
	common.tell(instance, F.d3Drop, "The hatch under your feet swings open!")
	if opened + 1 < #dropFloors then
		spawnDropFloor(instance, opened + 2)
	end
end

local function setupGlass(instance: Instance, fieldId: number)
	local room = glassRooms[fieldId]
	local state = instance.state
	if room == nil or glassCleared(state, fieldId) or state[`spawned{fieldId}`] == true then
		return
	end
	local field = instance:field(fieldId)
	if field == nil then
		return
	end
	field:setMobRespawn(false)
	state[`spawned{fieldId}`] = true
	state[`kills{fieldId}`] = 0
	for _, spawn in room.spawns do
		instance:spawnMobs(fieldId, spawn.mob, spawn.x, glassFloorY, 1)
	end
end

local function onGlassKill(instance: Instance, fieldId: number, templateId: number)
	local room = glassRooms[fieldId]
	local state = instance.state
	if room == nil or templateId == M.glassWall or glassCleared(state, fieldId) then
		return
	end
	local kills = core.numberOf(state, `kills{fieldId}`) + 1
	state[`kills{fieldId}`] = kills
	if kills < #room.spawns then
		return
	end
	state[`glass{fieldId}`] = true
	local field = instance:field(fieldId)
	if field ~= nil then
		field:removeMobs(M.glassWall)
	end
	common.tell(instance, fieldId, "The last android falls and the glass wall shatters!")
end

local function armDriveWallFallback(instance: Instance)
	if instance:mobCount(F.drive, M.driveWall) > 0 then
		instance:setTimer(driveWallTimer, driveWallFallbackSeconds)
	end
end

local function collapseDriveWalls(instance: Instance)
	local field = instance:field(F.drive)
	if field ~= nil and field:removeMobs(M.driveWall) > 0 then
		common.tell(instance, F.drive, "The cracked glass walls give way and shatter. The path to the elevator is open!")
	end
end

part.hooks.courses = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId == F.d3Drop then
			setupDrop(instance)
		elseif fieldId == F.drive then
			armDriveWallFallback(instance)
		else
			setupGlass(instance, fieldId)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, _killerId: number, _mobId: number)
		if fieldId == F.d3Drop then
			onDropKill(instance)
		elseif fieldId == F.drive then
			if templateId == M.driveWall then
				armDriveWallFallback(instance)
			end
		else
			onGlassKill(instance, fieldId, templateId)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == driveWallTimer then
			collapseDriveWalls(instance)
		end
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, b: any, _c: any, _d: any)
		local state = instance.state
		if name == "save" and type(a) == "number" and type(b) == "string" then
			state[`save{a}`] = b
			if a == F.d3Fan and b == "pt03" then
				state.fanTop = true
			end
		elseif name == "resume" and type(a) == "number" then
			state.resumeField = a
			state.resumePortal = if type(b) == "string" then b else nil
		elseif name == "hidden" and type(a) == "number" then
			state.hiddenFrom = a
		end
	end,
}

return part
