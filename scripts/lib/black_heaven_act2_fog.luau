--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act2_common")

local F = common.field
local N = common.npc
local S = common.step
local U = common.units
local K = common.scene
local M = common.mob

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	hooks = {} :: { [string]: core.Hooks },
}

local balloonSeconds = 3
local holdMs = 300000
local conferenceFloorY = 120
local bedroomFloorY = 58
local waistFloorY = 144
local deckFloorY = -237

local bedrooms = { F.bedroom1, F.bedroom2, F.bedroom3 }
local bedroomDoor = { "in01", "in02", "in03" }

type Wave = { mob: number, x: number, count: number }

local bedroomWaves: { { Wave } } = {
	{
		{ mob = M.doll, x = -250, count = 3 },
		{ mob = M.doll, x = 150, count = 3 },
		{ mob = M.doll, x = 500, count = 3 },
	},
	{
		{ mob = M.doll, x = -300, count = 3 },
		{ mob = M.doll, x = 0, count = 3 },
		{ mob = M.doll, x = 300, count = 3 },
		{ mob = M.doll, x = 580, count = 3 },
	},
	{
		{ mob = M.francis, x = 250, count = 1 },
		{ mob = M.doll, x = -200, count = 2 },
		{ mob = M.doll, x = 550, count = 2 },
	},
}

local barrelCopies = {
	{ x = -2312, y = deckFloorY },
	{ x = -1324, y = deckFloorY },
	{ x = -1272, y = deckFloorY },
}
local realBarrelX = -2362

local function plain(user: User, npcId: number, text: string)
	core.plain(user, npcId, text)
end

local function bedroomIndex(fieldId: number): number?
	return table.find(bedrooms, fieldId)
end

local function roomFlag(index: number): string
	return `room{index}`
end

local function spawnedFlag(index: number): string
	return `spawned{index}`
end

local function roomCleared(state: { [string]: any }?, index: number): boolean
	return core.flagOf(state, roomFlag(index))
end

local function allRoomsCleared(user: User, alsoCleared: number?): boolean
	if common.questDone(user, S.francis) then
		return true
	end
	local state = common.state(user)
	for index = 1, #bedrooms do
		if index ~= alsoCleared and not roomCleared(state, index) then
			return false
		end
	end
	return true
end

local function bedroomStatus(user: User): string
	local state = common.state(user)
	local parts: { string } = {}
	for index = 1, #bedrooms do
		local mark = if roomCleared(state, index) then "searched" else "not searched"
		table.insert(parts, `Bedroom {index}: {mark}`)
	end
	return table.concat(parts, ", ")
end

part.enter["enter_350024002"] = function(user: User, _field: Field)
	if not common.seen(user, K.midnight) then
		common.lock(user)
		user:delay(1000)
		user:monologue("\r\n\r\nThat night the Lumiere crept on through the fog, its lanterns dimmed.")
		user:monologue("\r\nNo one aboard could sleep. Everyone had seen the shape in the clouds.", true)
		common.markSeen(user, K.midnight)
	end
	core.go(user, F.nightConference)
end

local function nightMeeting(user: User)
	common.spawn(user, N.cygnus, -150, conferenceFloorY)
	common.spawn(user, N.neinheart, -20, conferenceFloorY)
	common.spawn(user, N.athena, 110, conferenceFloorY, true)
	common.spawn(user, N.claudine, 240, conferenceFloorY, true)
	common.talk(user)
	core.say(user, N.neinheart, 0, "Black Heaven. A flying fortress. The carrier we fought today was only its escort.")
	core.say(user, N.claudine, 3, "If that thing reaches the continent, nothing we have will stop it.")
	core.say(user, N.athena, 0, "Then we need to know how it works. Its decks, its weapons, its weak points...")
	common.done(user)
	common.sound(user, "shuffle")
	common.talk(user)
	core.say(user, N.cygnus, 2, "What was that? Did you hear it too?")
	core.say(user, N.neinheart, 1, `It came from the crew quarters. #b{user.name}#k, search the bedrooms. Now.`)
	common.done(user)
	common.markSeen(user, K.nightMeeting)
end

part.enter["enter_350024100"] = function(user: User, _field: Field)
	if not common.seen(user, K.nightMeeting) then
		nightMeeting(user)
	end
	if not allRoomsCleared(user) then
		user:message("Search the bedrooms: go out to the Waist Deck, then through the door on the right.")
	end
end

part.enter["enter_350024200"] = function(user: User, _field: Field)
	if allRoomsCleared(user) then
		user:message("Something is moving on the main deck. Go through the center door.")
	else
		user:message("The hallway to the bedrooms is through the door on the right.")
	end
end

part.portal["350024200_hid00"] = function(user: User, _portal: Portal)
	user:balloonMessage("Someone giggles in the dark... Hehehe...", balloonSeconds)
end

part.portal["350024200_left"] = function(user: User, _portal: Portal)
	core.go(user, F.nightConference, "out00")
end

part.portal["350024200_right"] = function(user: User, _portal: Portal)
	core.go(user, F.nightHallway, "out00")
end

local function toMainDeck(user: User)
	if common.seen(user, K.chase) then
		core.go(user, F.barrelDeck)
		return
	end
	core.go(user, F.nightWaistChase)
end

part.portal["350024200_center"] = function(user: User, portal: Portal)
	if not allRoomsCleared(user) then
		user:message("Search the bedrooms first. The hallway is through the door on the right.")
		portal:refuse()
		return
	end
	toMainDeck(user)
end

part.enter["enter_350024300"] = function(user: User, _field: Field)
	if allRoomsCleared(user) then
		user:message("The bedrooms are clear. Back to the Waist Deck and on to the main deck!")
		return
	end
	user:message(bedroomStatus(user))
end

part.portal["350024300_out00"] = function(user: User, _portal: Portal)
	core.go(user, F.nightWaist, "right")
end

for index, door in bedroomDoor do
	part.portal[`350024300_{door}`] = function(user: User, _portal: Portal)
		core.go(user, bedrooms[index], "out00")
	end
end

part.portal["350024300_in00"] = function(user: User, portal: Portal)
	user:message("Neinheart's cabin is locked. No one has been in here.")
	portal:refuse()
end

local function leaveBedroom(index: number): (User, Portal) -> ()
	return function(user: User, portal: Portal)
		if bedroomIndex(user.fieldId) ~= index then
			portal:refuse()
			return
		end
		local emptied = user.field:mobCount() == 0 and core.flagOf(common.state(user), spawnedFlag(index))
		if emptied then
			user:signalInstance("room", index)
		end
		if allRoomsCleared(user, if emptied then index else nil) then
			toMainDeck(user)
			return
		end
		core.go(user, F.nightHallway, bedroomDoor[index])
	end
end

part.portal["350024400_out00"] = leaveBedroom(1)
part.portal["350024500_out00"] = leaveBedroom(2)
part.portal["350024600_out00"] = leaveBedroom(3)

local bedroomLines: { string } = {
	"Francis's puppets! The room is full of them!",
	"More dolls... he's been busy.",
	"There! That's Francis! ...Or is it?",
}

local function bedroomEnter(user: User, _field: Field)
	local index = bedroomIndex(user.fieldId)
	if index == nil then
		return
	end
	if roomCleared(common.state(user), index) or common.questDone(user, S.francis) then
		user:message("You've already searched this room.")
		return
	end
	user:balloonMessage(bedroomLines[index], balloonSeconds)
	user:message("Defeat everything in the room.")
end

part.enter["enter_350024400"] = bedroomEnter
part.enter["enter_350024500"] = bedroomEnter

part.enter["enter_350024201"] = function(user: User, _field: Field)
	if not common.seen(user, K.chase) then
		common.lock(user)
		local francis = common.spawn(user, N.francisActor, 450, waistFloorY)
		common.sound(user, "franAppear")
		if francis ~= 0 then
			user.field:npcAction(francis, "appear")
		end
		user:delay(1200)
		if francis ~= 0 then
			user.field:npcAction(francis, "laugh")
		end
		user:delay(1500)
		if francis ~= 0 then
			user.field:npcAction(francis, "disappear")
		end
		user:delay(1000)
		common.done(user)
		common.talk(user)
		core.say(user, N.francis, 0, "Hehehe! Too slow, too slow! Catch me on the main deck, if you can!")
		core.me(user, "Francis! I knew those puppets were his!")
		common.done(user)
		common.markSeen(user, K.chase)
	end
	core.go(user, F.barrelDeck)
end

local function barrelScene(user: User)
	local copies: { number } = {}
	common.lock(user)
	for _, spot in barrelCopies do
		local object = user.field:spawnNpc(N.francisUpsideDown, spot.x, spot.y)
		if object ~= 0 then
			table.insert(copies, object)
			user.field:npcAction(object, "appear")
		end
	end
	common.sound(user, "franAppear")
	user:delay(1200)
	for _, object in copies do
		user.field:npcAction(object, "laugh")
	end
	user:delay(1000)
	common.done(user)
	common.talk(user)
	core.say(user, N.francis, 1, "Hehehe! Which barrel? Which Francis? You'll never find the real me!")
	core.me(user, "(Dolls... he's hiding behind copies of himself!)")
	common.done(user)
	local oz = common.spawn(user, N.oz, -1700, deckFloorY)
	common.talk(user)
	plain(user, N.oz, "Leave this to me. Dolls don't breathe, and only one of those barrels is breathing.")
	common.done(user)
	common.lock(user)
	if oz ~= 0 then
		user.field:npcAction(oz, "attack")
	end
	user:delay(600)
	for _, object in copies do
		user.field:npcAction(object, "boom")
	end
	common.sound(user, "explosion2")
	user:delay(1200)
	for _, object in copies do
		user.field:removeNpc(object)
	end
	local barrel = common.spawn(user, N.francisBarrel, realBarrelX, deckFloorY)
	if barrel ~= 0 then
		user.field:npcAction(barrel, "move")
	end
	user:delay(1000)
	common.done(user)
	common.talk(user)
	plain(user, N.oz, "Found you. The barrel on the far left.")
	core.say(user, N.francis, 3, "Waaah! Okay, okay! I give up! Don't set me on fire!")
	common.done(user)
end

part.enter["enter_350024700"] = function(user: User, _field: Field)
	if not common.questDone(user, S.francis) then
		barrelScene(user)
		common.finishStep(user, S.francis, U.francis)
	end
	core.go(user, F.blueprintDeck)
end

local function blueprintScene(user: User)
	local francis = common.spawn(user, N.francis, -1600, deckFloorY)
	common.spawn(user, N.oz, -1690, deckFloorY, true)
	common.spawn(user, N.neinheart, -1820, deckFloorY, true)
	common.spawn(user, N.cygnus, -1920, deckFloorY, true)
	if francis ~= 0 then
		user.field:npcAction(francis, "tie", holdMs)
	end
	common.talk(user)
	core.say(user, N.francis, 0, "Fine, you caught me. But you'll want to hear what I have to say. I've seen Black Heaven. From the inside.")
	core.say(user, N.neinheart, 0, "Then talk.")
	common.done(user)
	if francis ~= 0 then
		user.field:npcAction(francis, "give")
	end
	common.talk(user)
	core.say(user, N.francis, 1, "Better! I'll give you its blueprints. Every deck, every gun. All I want in return is... a meeting. With Orchid.")
	core.say(user, N.neinheart, 1, "Orchid? ...Very well. When the war is over, you will have your meeting. You have my word.")
	core.say(user, N.francis, 2, "Hehe. I'll hold you to that, Neinheart.")
	core.say(user, N.cygnus, 0, "With these plans, we finally have a chance against Black Heaven.")
	core.say(user, N.neinheart, 0, `Rest while you can, #b{user.name}#k. The battle is over, but the real war starts now.`)
	common.done(user)
end

part.enter["enter_350024701"] = function(user: User, _field: Field)
	if common.questDone(user, core.actQuest(common.number)) then
		core.go(user, core.hub)
		return
	end
	blueprintScene(user)
	common.finishStep(user, S.complete, U.complete)
	core.finishAct(user, common.number, S.complete)
	core.startAct(user, require("lib/black_heaven_act3"))
end

local function spawnBedroom(instance: Instance, index: number)
	local fieldId = bedrooms[index]
	instance.state[spawnedFlag(index)] = true
	for _, wave in bedroomWaves[index] do
		instance:spawnMobs(fieldId, wave.mob, wave.x, bedroomFloorY, wave.count)
	end
end

local function markRoom(instance: Instance, index: number)
	local state = instance.state
	if state[roomFlag(index)] == true then
		return
	end
	state[roomFlag(index)] = true
	local left = 0
	for room = 1, #bedrooms do
		if state[roomFlag(room)] ~= true then
			left += 1
		end
	end
	if left == 0 then
		common.tell(instance, bedrooms[index], "The last puppet falls. Francis must be up on the main deck!")
	else
		common.tell(instance, bedrooms[index], `The room falls quiet. {left} more to search.`)
	end
end

part.hooks.fog = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		local index = bedroomIndex(fieldId)
		if index == nil or instance.state[roomFlag(index)] == true then
			return
		end
		if instance:mobCount(fieldId) == 0 then
			spawnBedroom(instance, index)
		end
	end,
	onMobDie = function(instance: Instance, _templateId: number, fieldId: number, _killerId: number, _mobId: number)
		local index = bedroomIndex(fieldId)
		if index == nil then
			return
		end
		if instance.state[spawnedFlag(index)] == true and instance:mobCount(fieldId) == 0 then
			markRoom(instance, index)
		end
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		if name ~= "room" or type(a) ~= "number" then
			return
		end
		local index = math.floor(a)
		local fieldId = bedrooms[index]
		if fieldId == nil or instance.state[spawnedFlag(index)] ~= true or instance:mobCount(fieldId) > 0 then
			return
		end
		markRoom(instance, index)
	end,
}

return part
