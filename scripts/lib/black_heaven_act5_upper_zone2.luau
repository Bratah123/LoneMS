--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act5_upper_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local I = common.item
local SC = common.scene
local NEED = common.need

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local floorY = 61
local neinheartAtContainerX = -420
local setBombMs = 3000
local blastMs = 1500
local shaftFloorY = 199
local neinheartAtShaftX = 980

local function containerBlown(user: User): boolean
	return user:questState(Q.bomb) == 2
end

local function containerRoom(user: User): number
	if containerBlown(user) then
		return F.r2800
	end
	return F.r2500
end

local function hatchOpen(user: User): boolean
	return common.flagged(user, "hatch")
end

common.addRoutes(part.portal, {
	goto_maze2050 = { from = { F.hub2 }, to = F.r2050, at = "sp" },
	fake_maze2150 = { from = { F.r2050 }, to = F.r2150, at = "goto_2050" },
	go_maze2100 = { from = { F.r2050 }, to = F.r2100, at = "goto_2050" },
	fake_maze2050 = { from = { F.r2150 }, to = F.r2050, at = "goto_2150" },
	back_maze2050 = { from = { F.r2100 }, to = F.r2050, at = "goto_2100" },
	go_maze2200 = { from = { F.r2100 }, to = F.r2200, at = "goto_2100" },
	back_maze2100 = { from = { F.r2200 }, to = F.r2100, at = "goto_2200" },
	go_maze2250 = { from = { F.r2200 }, to = F.r2250, at = "goto_2200" },
	back_maze2200 = { from = { F.r2250 }, to = F.r2200, at = "goto_2250" },
	fake_maze2300 = { from = { F.r2250 }, to = F.r2300, at = "goto_2250" },
	go_maze2350 = { from = { F.r2250 }, to = F.r2350, at = "goto_2250" },
	fake_maze2250 = { from = { F.r2300 }, to = F.r2250, at = "goto_2300" },
	back_maze2250 = { from = { F.r2350 }, to = F.r2250, at = "goto_2350" },
	go_maze2400 = { from = { F.r2350 }, to = F.r2400, at = "goto_2350" },
	back_maze2350 = { from = { F.r2400 }, to = F.r2350, at = "goto_2400" },
	go_maze2450 = { from = { F.r2400 }, to = F.r2450, at = "goto_2400" },
	go_maze2550 = { from = { F.r2400 }, to = F.vent2550, at = "goto_2400" },
	back_maze2400 = { from = { F.r2450 }, to = F.r2400, at = "goto_2450" },
	go_maze2500 = { from = { F.r2450 }, to = containerRoom, at = "goto_2450" },
	back_maze2450 = { from = { F.r2500, F.r2800 }, to = F.r2450, at = "goto_2500" },
	goto_maze2550 = { from = { F.r2500, F.r2800 }, to = F.vent2550, at = "goto_2500" },
	back_maze2400a = { from = { F.vent2550 }, to = F.r2400, at = "goto_2550" },
	go_maze2500a = { from = { F.vent2550 }, to = containerRoom, at = "goto_2550" },
	go_maze2600 = { from = { F.r2800 }, to = F.r2600, at = "goto_2500" },
	back_maze2500 = { from = { F.r2600 }, to = containerRoom, at = "goto_2600" },
	go_maze2650 = { from = { F.r2600 }, to = F.r2650, at = "goto_2600" },
	back_maze2600 = { from = { F.r2650 }, to = F.r2600, at = "goto_2650" },
	back_maze2650 = { from = { F.vent2700 }, to = F.r2650, at = "goto_2700" },
	go_maze2900 = { from = { F.vent2700 }, to = F.r2900, at = "sp" },
})

part.portal["goto_maze2700"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.r2650 or common.state(user) == nil then
		portal:refuse()
		return
	end
	if hatchOpen(user) then
		core.go(user, F.vent2700, "goto_2650")
		return
	end
	if user:itemCount(I.cardKey) == 0 then
		portal:refuse()
		user:message("A security hatch with a card slot. It needs a Black Heaven Entry Pass.")
		return
	end
	user:removeItem(I.cardKey, 1)
	user:signalInstance("flag", "hatch")
	common.sound(user, "door_open")
	core.go(user, F.vent2700, "goto_2650")
end

local function materialsHint(user: User)
	local materials = user:quest(Q.materials)
	if materials.state == 1 then
		user:message(
			`Wire Bundles: {user:itemCount(I.wire)} / {NEED.wire}, Unstable Batteries: {user:itemCount(I.battery)} / {NEED.battery}.`
		)
	elseif user:questState(Q.bomb) == 1 then
		user:message("Set Neinheart's explosive at the bottom left corner of the container.")
	end
end

part.enter["enter_350051500"] = function(user: User, _field: Field)
	if common.state(user) == nil then
		return
	end
	if not common.seen(user, SC.ride) then
		common.talkScene(user)
		core.say(user, N.neinheart, 0, "Going down. The blueprints show a second zone below this one, just as tangled as the first.")
		core.say(user, N.neinheart, 1, "Gelimer built this place to keep intruders lost. Good thing we brought a map.")
		core.me(user, "Let's find the next elevator, then.")
		common.endScene(user)
		common.markSeen(user, SC.ride)
	end
	core.go(user, F.hub2, "sp")
end

part.enter["enter_350052000"] = function(user: User, _field: Field)
	if common.state(user) == nil or user:questState(S.zone2) == 2 then
		return
	end
	user:message("Enter the maze. Neinheart's radar shows where you are.")
end

local function openRadar(user: User)
	if common.once(user, "radar2") then
		user:openUI(core.ui.maze)
		common.radio(user, "New zone, new map. The radar's updated.")
	end
end

local function startMaterials(user: User)
	local materials = user:quest(Q.materials)
	if materials.state ~= 0 then
		return
	end
	common.talkScene(user)
	core.say(user, N.neinheart, 1, "A cargo container, jammed right across the corridor. There's no going around it.")
	core.say(user, N.neinheart, 0, "So we go through. Bring me Wire Bundles and Unstable Batteries from the androids and I'll make an explosive.")
	common.endScene(user)
	core.record(user, Q.materials, "no", "1")
	materials:forceStart()
	user:message(`Collect {NEED.wire} Wire Bundles and {NEED.battery} Unstable Batteries and bring them to Neinheart.`)
end

local function enterRoom(user: User)
	if common.state(user) == nil then
		return
	end
	common.enterMazeRoom(user)
	materialsHint(user)
end

local mazeRooms = {
	F.r2050,
	F.r2100,
	F.r2150,
	F.r2200,
	F.r2250,
	F.r2300,
	F.r2350,
	F.r2400,
	F.r2450,
	F.r2500,
	F.r2600,
	F.r2650,
	F.r2800,
}

local roomExtras: { [number]: (User) -> () } = {
	[F.r2050] = openRadar,
	[F.r2500] = function(user: User)
		if containerBlown(user) then
			core.go(user, F.r2800, "sp")
			return
		end
		core.spawnNpc(user, N.neinheart, neinheartAtContainerX, floorY, true)
		startMaterials(user)
	end,
	[F.r2800] = function(user: User)
		core.spawnNpc(user, N.neinheart, neinheartAtContainerX, floorY, true)
		if not common.flagged(user, "guard2Down") and common.once(user, "guard2Hint") then
			common.radio(user, "Another officer, right behind the wreck! Take his Card Key!")
		end
	end,
}

for _, fieldId in mazeRooms do
	part.enter[`enter_{fieldId}`] = function(user: User, _field: Field)
		enterRoom(user)
		local extra = roomExtras[fieldId]
		if extra ~= nil and common.state(user) ~= nil then
			extra(user)
		end
	end
end

part.enter["enter_350052550"] = function(_user: User, _field: Field) end
part.enter["enter_350052700"] = function(_user: User, _field: Field) end

part.enter["enter_350052750"] = function(user: User, _field: Field)
	if common.state(user) ~= nil and common.once(user, "hidden2") then
		user:message("Another hidden storeroom. Break the box to see what's inside.")
	end
end

local function blowContainer(user: User, bomb: Quest)
	common.talkScene(user)
	user:removeItem(I.bomb, 1)
	common.npcAction(user, N.container, "setbomb")
	core.say(user, N.neinheart, 0, "Bottom left corner, wedged in tight. Good. Now get back!")
	user:delay(setBombMs)
	common.sound(user, "explosion3")
	user:tremble(true, 0, 3)
	common.npcAction(user, N.container, "gone")
	user:delay(blastMs)
	core.say(user, N.neinheart, 1, "...Well. That's one way through. Keep moving before the whole deck hears about it.")
	common.endScene(user)
	core.record(user, Q.bomb, "no", "1")
	if bomb.state ~= 2 then
		bomb:forceComplete()
	end
	core.go(user, F.r2800, "sp")
end

part.npc["Npc_1540757"] = function(_npc: Npc, user: User)
	if common.state(user) == nil or user.fieldId ~= F.r2500 then
		return
	end
	local materials = user:quest(Q.materials)
	local bomb = user:quest(Q.bomb)
	if materials.state == 0 then
		startMaterials(user)
		return
	end
	if materials.state == 1 then
		if user:itemCount(I.wire) < NEED.wire or user:itemCount(I.battery) < NEED.battery then
			materialsHint(user)
			return
		end
		if not materials:complete(N.neinheart) then
			user:message("Make some room in your inventory first.")
			return
		end
	end
	if bomb.state == 0 then
		common.talkScene(user)
		core.say(user, N.neinheart, 0, "Wire, batteries... crude, but it will do. Here. Set it as close to the container as you can.")
		common.endScene(user)
		if bomb.state == 0 and not bomb:forceStart() then
			user:message("Make some room in your Etc inventory first.")
			return
		end
	end
	if bomb.state == 2 then
		core.go(user, F.r2800, "sp")
		return
	end
	if user:itemCount(I.bomb) == 0 then
		common.talkScene(user)
		core.say(user, N.neinheart, 1, "Lost it already? I made a spare, just in case. Try not to drop this one.")
		common.endScene(user)
		user:gainItem(I.bomb, 1)
		return
	end
	blowContainer(user, bomb)
end

part.portal["bh_2100talk"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "talk2100") then
		common.radio(user, "Surveillance robots. They can't be destroyed. Slip past them, and no skills in here.")
	end
end

part.portal["bh_2550talka"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "talk2550a") then
		common.radio(user, "This vent comes out by the container. Watch the steam.")
	end
end

part.portal["bh_2550talkb"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "talk2550b") then
		common.radio(user, "Almost through. Drop down on the far side.")
	end
end

part.portal["bh_2700talk"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "talk2700") then
		common.radio(user, "The radar shows open space past this vent. Something big down there. Careful.")
	end
end

part.portal["bh_d1_hid_out2"] = function(user: User, _portal: Portal)
	local origin = core.numberOf(common.state(user), "hidOrigin")
	if common.hiddenRoomOf[origin] ~= F.hidden2 then
		origin = F.r2250
	end
	core.go(user, origin, "hidNpc")
end

local function partingScene(user: User)
	core.spawnNpc(user, N.neinheart, neinheartAtShaftX, shaftFloorY, true)
	common.talkScene(user)
	core.say(user, N.neinheart, 1, "The radar loses the trail here. This shaft drops straight into the Deep Hold.")
	core.say(user, N.neinheart, 0, "I'll take the long way around and gather the others. Go down ahead of me, and be careful.")
	core.me(user, "Understood. See you below.")
	common.endScene(user)
end

local function dropDown(user: User)
	user:removeFollowers()
	if user:questState(S.zone2) == 2 then
		common.next(user, common.lowerFirstChapter)
		return
	end
	core.step(user, S.zone2, true)
	common.next(user, common.lowerFirstChapter, U.zone2)
end

part.enter["enter_350052900"] = function(user: User, _field: Field)
	if common.state(user) == nil then
		return
	end
	if user:questState(S.zone2) == 2 then
		dropDown(user)
		return
	end
	common.enterMazeRoom(user)
	if not common.seen(user, SC.shaft) then
		partingScene(user)
		common.markSeen(user, SC.shaft)
	end
	user:message("Drop down the shaft on the left to reach the Deep Hold.")
end

part.portal["downfall"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.r2900 or common.state(user) == nil then
		portal:refuse()
		return
	end
	dropDown(user)
end

part.hooks.zone2 = common.mazeHooks()

return part
