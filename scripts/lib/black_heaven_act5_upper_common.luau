--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")

local common = {}

common.number = 5
common.lowerFirstChapter = "trust"

common.step = {
	within = 33270,
	zone1 = 33271,
	zone2 = 33272,
}

common.units = {
	within = 150,
	zone1 = 200,
	zone2 = 250,
}

common.quest = {
	farewell = 33223,
	chips = 33225,
	moreChips = 33226,
	materials = 33227,
	bomb = 33228,
}

common.need = {
	chips = 10,
	moreChips = 30,
	wire = 10,
	battery = 30,
}

common.item = {
	chip = 4034275,
	moreChip = 4034276,
	battery = 4034273,
	wire = 4034274,
	bomb = 4034279,
	cardKey = 4009324,
	diary = 2433402,
	bossNote = 2433408,
	elixir = 2000004,
}

common.elixirsPerBox = 5

common.mob = {
	security = 8240085,
	boxZone1 = 8240095,
	boxZone2 = 8240112,
}

common.field = {
	gate = 350050000,
	path1 = 350050100,
	path2 = 350050200,
	elevator = 350050300,
	hub1 = 350051000,
	r1050 = 350051050,
	r1100 = 350051100,
	r1150 = 350051150,
	r1200 = 350051200,
	vent1250 = 350051250,
	r1300 = 350051300,
	r1350 = 350051350,
	r1400 = 350051400,
	vent1450 = 350051450,
	ride = 350051500,
	hidden1 = 350051550,
	hub2 = 350052000,
	r2050 = 350052050,
	r2100 = 350052100,
	r2150 = 350052150,
	r2200 = 350052200,
	r2250 = 350052250,
	r2300 = 350052300,
	r2350 = 350052350,
	r2400 = 350052400,
	r2450 = 350052450,
	r2500 = 350052500,
	vent2550 = 350052550,
	r2600 = 350052600,
	r2650 = 350052650,
	vent2700 = 350052700,
	hidden2 = 350052750,
	r2800 = 350052800,
	r2900 = 350052900,
}

common.npc = {
	cygnus = 1540450,
	neinheart = 1540732,
	irvin = 1540704,
	athena = 1540453,
	gupi = 1540454,
	belle = 1540431,
	brighton = 1540611,
	youngIrvin = 1540758,
	youngMartini = 1540759,
	youngGelimer = 1540760,
	hiddenEntrance = 1540718,
	elevatorEntrance = 1540719,
	tripleLockDoor = 1540731,
	lever = 1540752,
	container = 1540757,
}

common.follower = {
	neinheart = 80001636,
	irvin = 80001632,
}

common.scene = {
	gate = "ug",
	elevator = "uel",
	zone1 = "ud1",
	ride = "uz2",
	shaft = "u29",
}

do
	local used: { [string]: string } = {}
	for name, key in common.scene :: { [string]: string } do
		assert(used[key] == nil, `black heaven act 5 upper scenes {used[key]} and {name} share the key {key}`)
		used[key] = name
	end
end

export type Cell = { area: string, x: number, y: number }

local zone1Area = "D1_Z05"
local zone2Area = "D1_Z33"

local F = common.field

common.cell = {
	[F.r1050] = { area = zone1Area, x = 0, y = 0 },
	[F.r1100] = { area = zone1Area, x = 1, y = 0 },
	[F.r1150] = { area = zone1Area, x = 1, y = 1 },
	[F.r1200] = { area = zone1Area, x = 2, y = 0 },
	[F.r1300] = { area = zone1Area, x = 3, y = 1 },
	[F.r1350] = { area = zone1Area, x = 3, y = 2 },
	[F.r1400] = { area = zone1Area, x = 4, y = 2 },
	[F.r2050] = { area = zone2Area, x = 0, y = 2 },
	[F.r2100] = { area = zone2Area, x = 1, y = 2 },
	[F.r2150] = { area = zone2Area, x = 1, y = 3 },
	[F.r2200] = { area = zone2Area, x = 2, y = 2 },
	[F.r2250] = { area = zone2Area, x = 2, y = 1 },
	[F.r2300] = { area = zone2Area, x = 2, y = 3 },
	[F.r2350] = { area = zone2Area, x = 2, y = 0 },
	[F.r2400] = { area = zone2Area, x = 3, y = 0 },
	[F.r2450] = { area = zone2Area, x = 4, y = 0 },
	[F.r2500] = { area = zone2Area, x = 4, y = 1 },
	[F.r2800] = { area = zone2Area, x = 4, y = 1 },
	[F.r2600] = { area = zone2Area, x = 3, y = 3 },
	[F.r2650] = { area = zone2Area, x = 5, y = 2 },
	[F.r2900] = { area = zone2Area, x = 5, y = 3 },
} :: { [number]: Cell }

common.hiddenRoomOf = {
	[F.r1100] = F.hidden1,
	[F.r1200] = F.hidden1,
	[F.r2250] = F.hidden2,
	[F.r2300] = F.hidden2,
	[F.r2400] = F.hidden2,
	[F.r2800] = F.hidden2,
} :: { [number]: number }

common.guardSpot = {
	[F.r1400] = { x = 1300, y = 61, down = "guard1Down", after = "guardCalled" },
	[F.r2800] = { x = 1300, y = 61, down = "guard2Down" },
} :: { [number]: { x: number, y: number, down: string, after: string? } }

common.boxSpot = {
	[F.hidden1] = { mob = common.mob.boxZone1, x = 150, y = 63, paper = common.item.diary, lootedKey = "ub1" },
	[F.hidden2] = { mob = common.mob.boxZone2, x = 150, y = 63, paper = common.item.bossNote, lootedKey = "ub2" },
} :: { [number]: { mob: number, x: number, y: number, paper: number, lootedKey: string } }

local lootedValue = "1"

local soundPath = "SoundEff.img/blackHeaven/"
local maxFlagLength = 24

function common.state(user: User): { [string]: any }?
	return user.instanceState
end

function common.seen(user: User, key: string): boolean
	return core.seen(user, common.number, key)
end

function common.markSeen(user: User, key: string)
	core.markSeen(user, common.number, key)
end

function common.talkScene(user: User)
	direction.begin(user, { lock = false })
end

function common.endScene(user: User)
	direction.finish(user)
end

function common.sound(user: User, name: string)
	user:fieldSound(soundPath .. name)
end

function common.once(user: User, key: string): boolean
	local state = user.instanceState
	if state == nil or state[key] == true then
		return false
	end
	user:signalInstance("flag", key)
	return true
end

function common.npcAction(user: User, templateId: number, action: string)
	local object = user.field:findNpc(templateId)
	if object ~= 0 then
		user.field:npcAction(object, action)
	end
end

function common.enterMazeRoom(user: User)
	local cell = common.cell[user.fieldId]
	if cell ~= nil then
		core.maze(user, cell.area, cell.x, cell.y)
	end
end

function common.isMazeField(fieldId: number): boolean
	return fieldId >= F.r1050 and fieldId <= F.r2900
end

function common.radio(user: User, text: string)
	user:balloonMessage(`Neinheart (radio): {text}`, 4)
end

function common.next(user: User, key: string, units: number?)
	core.nextIn(user, common.number, key, units)
end

export type Route = {
	from: { number },
	to: number | (User) -> number,
	at: string,
	open: ((User) -> boolean)?,
	refusal: string?,
}

function common.followRoute(user: User, portal: Portal, route: Route)
	if table.find(route.from, user.fieldId) == nil then
		portal:refuse()
		return
	end
	local open = route.open
	if open ~= nil and not open(user) then
		portal:refuse()
		local refusal = route.refusal
		if refusal ~= nil then
			user:message(refusal)
		end
		return
	end
	local to = route.to
	local target = if type(to) == "number" then to else to(user)
	core.go(user, target, route.at)
end

function common.addRoutes(portals: { [string]: (User, Portal) -> () }, routes: { [string]: Route })
	for script, route in routes do
		assert(portals[script] == nil, `black heaven act 5 upper routes {script} twice`)
		portals[script] = function(user: User, portal: Portal)
			common.followRoute(user, portal, route)
		end
	end
end

function common.flagged(user: User, key: string): boolean
	return core.flagOf(user.instanceState, key)
end

local function members(instance: Instance, killerId: number): { number }
	if killerId ~= 0 then
		return { killerId }
	end
	return instance:members()
end

local function giveOnce(instance: Instance, characterId: number, itemId: number, count: number)
	if instance:itemCount(characterId, itemId) == 0 then
		instance:giveItem(characterId, itemId, count)
	end
end

local function onSignal(instance: Instance, name: string, _characterId: number, a: any, b: any, _c: any, _d: any)
	local state = instance.state
	if name == "flag" and type(a) == "string" and #a <= maxFlagLength then
		state[a] = true
	elseif name == "save" and type(a) == "number" and type(b) == "string" then
		state[`save{a}`] = b
	elseif name == "origin" and type(a) == "number" and common.hiddenRoomOf[a] ~= nil then
		state.hidOrigin = a
	end
end

local function boxLooted(instance: Instance, characterId: number, lootedKey: string): boolean
	return instance:questEx(characterId, core.actQuest(common.number), lootedKey) == lootedValue
end

local function anyoneMayLoot(instance: Instance, box: { paper: number, lootedKey: string }): boolean
	for _, id in instance:members() do
		if not boxLooted(instance, id, box.lootedKey) or instance:itemCount(id, box.paper) == 0 then
			return true
		end
	end
	return false
end

local function spawnRoomMobs(instance: Instance, fieldId: number)
	local state = instance.state
	local guard = common.guardSpot[fieldId]
	if guard ~= nil and (guard.after == nil or state[guard.after] == true) and state[guard.down] ~= true then
		if instance:mobCount(fieldId, common.mob.security) == 0 then
			instance:spawnMobs(fieldId, common.mob.security, guard.x, guard.y, 1)
		end
	end
	local box = common.boxSpot[fieldId]
	if
		box ~= nil
		and state[`looted{fieldId}`] ~= true
		and instance:mobCount(fieldId, box.mob) == 0
		and anyoneMayLoot(instance, box)
	then
		instance:spawnMobs(fieldId, box.mob, box.x, box.y, 1)
	end
end

local function onMobDie(instance: Instance, templateId: number, fieldId: number, killerId: number, _mobId: number)
	local state = instance.state
	local guard = common.guardSpot[fieldId]
	if templateId == common.mob.security and guard ~= nil and state[guard.down] ~= true then
		state[guard.down] = true
		for _, id in members(instance, killerId) do
			giveOnce(instance, id, common.item.cardKey, 1)
			instance:message(id, "The security officer dropped a Black Heaven Entry Pass. It should open a security lock.")
		end
		return
	end
	local box = common.boxSpot[fieldId]
	if box ~= nil and templateId == box.mob and state[`looted{fieldId}`] ~= true then
		state[`looted{fieldId}`] = true
		local actQuest = core.actQuest(common.number)
		for _, id in members(instance, killerId) do
			if not boxLooted(instance, id, box.lootedKey) then
				instance:giveItem(id, common.item.elixir, common.elixirsPerBox)
				instance:setQuestEx(id, actQuest, box.lootedKey, lootedValue)
				instance:message(id, "Inside the box: a few potions and some folded papers.")
			else
				instance:message(id, "Inside the box: some folded papers.")
			end
			giveOnce(instance, id, box.paper, 1)
		end
	end
end

function common.mazeHooks(): core.Hooks
	return {
		onEnter = function(instance: Instance, _user: User, fieldId: number)
			spawnRoomMobs(instance, fieldId)
		end,
		onSignal = onSignal,
		onMobDie = onMobDie,
	}
end

function common.plainHooks(): core.Hooks
	return {
		onSignal = onSignal,
	}
end

return common
