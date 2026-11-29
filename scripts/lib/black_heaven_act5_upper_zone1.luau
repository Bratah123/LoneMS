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
local neinheartAtElevatorX = 1020
local lockPlatformEdges = { 440, 600 }
local lockCount = 3
local lockLights = { "oneLight", "twoLight", "open" }
local elevatorOpenMs = 1500

local function leverPulled(user: User): boolean
	return common.flagged(user, "lever")
end

local function guardCalled(user: User): boolean
	return common.flagged(user, "guardCalled")
end

common.addRoutes(part.portal, {
	goto_maze1050 = { from = { F.hub1 }, to = F.r1050, at = "sp" },
	go_maze1100 = { from = { F.r1050 }, to = F.r1100, at = "goto_1050" },
	back_maze1050 = { from = { F.r1100 }, to = F.r1050, at = "goto_1100" },
	fake_maze1150 = { from = { F.r1100 }, to = F.r1150, at = "goto_1100" },
	goto_maze1200 = { from = { F.r1100 }, to = F.r1200, at = "goto_1100" },
	fake_maze1100 = { from = { F.r1150 }, to = F.r1100, at = "goto_1150" },
	back_maze1100 = { from = { F.r1200 }, to = F.r1100, at = "goto_1200" },
	goto_maze1250 = {
		from = { F.r1200 },
		to = F.vent1250,
		at = "goto_1200",
		open = leverPulled,
		refusal = "The vent hatch is sealed shut. A lever somewhere in this room must work it.",
	},
	back_maze1200 = { from = { F.vent1250 }, to = F.r1200, at = "goto_1250" },
	go_maze1300 = { from = { F.vent1250 }, to = F.r1300, at = "out00" },
	goto_maze1350 = { from = { F.r1300 }, to = F.r1350, at = "goto_1300" },
	goto_maze1450a = { from = { F.r1300 }, to = F.vent1450, at = "goto_1300" },
	back_maze1300 = { from = { F.r1350 }, to = F.r1300, at = "goto_1350" },
	never_maze1350 = { from = { F.r1400 }, to = F.r1350, at = "gogo_user" },
	goto_maze1450 = { from = { F.r1400 }, to = F.vent1450, at = "goto_1400" },
	back_maze1400 = { from = { F.vent1450 }, to = F.r1400, at = "goto_1450" },
	go_maze1300a = { from = { F.vent1450 }, to = F.r1300, at = "goto_1450" },
})

local function chipsHint(user: User)
	local chips = user:quest(Q.chips)
	local more = user:quest(Q.moreChips)
	if chips.state == 1 then
		user:message(`Security Chips: {user:itemCount(I.chip)} / {NEED.chips}. The androids past the vent above the steps carry them.`)
	elseif more.state == 1 then
		user:message(`Security Chips: {user:itemCount(I.moreChip)} / {NEED.moreChips}. The androids past the vent above the steps carry them.`)
	elseif chips.state == 2 and more.state == 0 then
		user:message("Head back to the elevator. Neinheart has news about the chips.")
	end
end

part.enter["enter_350051000"] = function(user: User, _field: Field)
	if common.state(user) == nil or user:questState(S.zone1) == 2 then
		return
	end
	if common.seen(user, SC.zone1) then
		user:message("Enter the maze. Neinheart's radar shows where you are.")
		return
	end
	common.talkScene(user)
	core.say(user, N.neinheart, 0, "We're in. Francis's blueprints came with something useful: a radar of this whole deck.")
	core.say(user, N.neinheart, 1, "Black Heaven is a maze of sealed zones. Only the elevators link them, and they lead deeper.")
	core.say(user, N.neinheart, 0, "Find this zone's elevator. I'll talk you through it on the radio and meet you there.")
	common.endScene(user)
	common.markSeen(user, SC.zone1)
	user:message("Enter the maze. Neinheart's radar shows where you are.")
end

local function openRadar(user: User)
	if common.once(user, "radar1") then
		user:openUI(core.ui.maze)
		common.radio(user, "The radar is up. The blinking dot is you.")
	end
end

local function enterRoom(user: User)
	if common.state(user) == nil then
		return
	end
	common.enterMazeRoom(user)
	chipsHint(user)
end

local mazeRooms = { F.r1050, F.r1100, F.r1150, F.r1200, F.r1300, F.r1350, F.r1400 }

local roomExtras: { [number]: (User) -> () } = {
	[F.r1050] = openRadar,
	[F.r1200] = function(user: User)
		if not leverPulled(user) and common.once(user, "leverHint") then
			common.radio(user, "There's a lever by the steps. It should work the vent hatch above.")
		end
	end,
	[F.r1300] = function(user: User)
		core.spawnNpc(user, N.neinheart, neinheartAtElevatorX, floorY, true)
		if common.once(user, "elevatorHint") then
			common.radio(user, "That's the elevator, and I'm right beside it. Try the door.")
		end
	end,
	[F.r1350] = function(user: User)
		local lit = 0
		for index = 1, lockCount do
			if common.flagged(user, `lock{index}`) then
				lit += 1
			end
		end
		if lit > 0 then
			common.npcAction(user, N.tripleLockDoor, lockLights[lit])
		end
	end,
	[F.r1400] = function(user: User)
		if guardCalled(user) and not common.flagged(user, "guard1Down") and common.once(user, "guard1Hint") then
			common.radio(user, "There's the officer. Take that Card Key!")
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

part.enter["enter_350051250"] = function(_user: User, _field: Field) end
part.enter["enter_350051450"] = function(_user: User, _field: Field) end

part.enter["enter_350051550"] = function(user: User, _field: Field)
	if common.state(user) ~= nil and common.once(user, "hidden1") then
		user:message("A hidden storeroom. Break the box to see what's inside.")
	end
end

local function startChips(user: User, chips: Quest)
	common.talkScene(user)
	core.say(user, N.neinheart, 0, "Locked. The panel wants an authenticated security chip before it will move.")
	core.say(user, N.neinheart, 1, "The androids in this zone carry chips. Climb the steps to the vent; there's an android post past it. Bring me 10.")
	common.endScene(user)
	core.record(user, Q.chips, "no", "1")
	if chips.state == 0 then
		chips:forceStart()
	end
	user:message(`Collect {NEED.chips} Security Chips from the androids and bring them to Neinheart.`)
end

local function completeWithItems(user: User, quest: Quest, items: { [number]: number }): boolean
	for itemId, count in items do
		if user:itemCount(itemId) < count then
			return false
		end
	end
	if quest:complete(N.neinheart) then
		return true
	end
	user:message("Make some room in your inventory first.")
	return false
end

local function startMoreChips(user: User, more: Quest)
	common.talkScene(user)
	core.say(user, N.neinheart, 1, "...Nothing. The chips you brought are burnt through. The panel won't accept a single one.")
	core.say(user, N.neinheart, 0, "We need more of them, and in better shape. Bring me 30 and I'll piece together one that works.")
	common.endScene(user)
	core.record(user, Q.moreChips, "no", "1")
	if more.state == 0 then
		more:forceStart()
	end
	user:message(`Collect {NEED.moreChips} more Security Chips and bring them to Neinheart.`)
end

local function callGuard(user: User)
	common.talkScene(user)
	core.say(user, N.neinheart, 1, "Still refused. These chips were never going to be enough. The panel only answers to a real Card Key.")
	core.say(user, N.neinheart, 0, "Wait. The radar's showing a second signal, blinking, in the android post past the vent. A Black Wings security officer.")
	core.say(user, N.neinheart, 0, "Officers carry Card Keys. Take that key from him and bring it here.")
	common.endScene(user)
	user:signalInstance("flag", "guardCalled")
	user:message("Defeat the security officer in the android post past the vent and take his Card Key.")
end

local function rideDown(user: User)
	common.talkScene(user)
	common.npcAction(user, N.elevatorEntrance, "open")
	common.sound(user, "door_open")
	user:delay(elevatorOpenMs)
	core.say(user, N.neinheart, 0, "The Card Key worked. Get in. The next zone is right below us.")
	common.endScene(user)
	user:removeItem(I.cardKey, 1)
	core.step(user, S.zone1, true)
	common.next(user, "zone2", U.zone1)
end

part.portal["goto_ele"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.r1300 or common.state(user) == nil then
		portal:refuse()
		return
	end
	local chips = user:quest(Q.chips)
	local more = user:quest(Q.moreChips)
	if more.state == 2 and user:itemCount(I.cardKey) > 0 then
		rideDown(user)
		return
	end
	portal:refuse()
	if chips.state == 0 then
		startChips(user, chips)
		return
	end
	if chips.state == 1 then
		if not completeWithItems(user, chips, { [I.chip] = NEED.chips }) then
			chipsHint(user)
			return
		end
	end
	if more.state == 0 then
		startMoreChips(user, more)
		return
	end
	if more.state == 1 then
		if not completeWithItems(user, more, { [I.moreChip] = NEED.moreChips }) then
			chipsHint(user)
			return
		end
	end
	if not guardCalled(user) then
		callGuard(user)
		return
	end
	user:message("The elevator needs a Card Key. Defeat the security officer in the android post past the vent.")
end

local function lockIndex(x: number): number
	for index, edge in lockPlatformEdges do
		if x < edge then
			return index
		end
	end
	return lockCount
end

local function locksReleased(state: { [string]: any }, except: number?): number
	local lit = 0
	for index = 1, lockCount do
		if index ~= except and state[`lock{index}`] == true then
			lit += 1
		end
	end
	return lit
end

part.portal["bh_1350_check1"] = function(user: User, portal: Portal)
	local state = common.state(user)
	if state == nil or user.fieldId ~= F.r1350 then
		return
	end
	local index = lockIndex(portal.x)
	if state[`lock{index}`] == true then
		return
	end
	user:signalInstance("flag", `lock{index}`)
	local lit = locksReleased(state, index) + 1
	common.npcAction(user, N.tripleLockDoor, lockLights[lit])
	common.sound(user, "switch_push")
	if lit >= lockCount then
		user:balloonMessage("All three locks are released. The door is open!", 3)
	else
		user:balloonMessage(`Lock released. {lit} of {lockCount}.`, 3)
	end
end

part.npc["Npc_1540731"] = function(npc: Npc, user: User)
	local state = common.state(user)
	if state == nil or user.fieldId ~= F.r1350 then
		return
	end
	local lit = locksReleased(state, nil)
	if lit >= lockCount then
		core.go(user, F.r1400, "goto_1350")
		return
	end
	npc:sayOk(`A heavy door with three lock lights. {lit} of {lockCount} are lit. The lock switches must be on the platforms above it.`, { noEsc = true })
end

part.npc["Npc_1540752"] = function(npc: Npc, user: User)
	if common.state(user) == nil or user.fieldId ~= F.r1200 then
		return
	end
	if leverPulled(user) then
		npc:sayOk("The lever is already down. The vent hatch above the steps stands open.", { noEsc = true })
		return
	end
	user:signalInstance("flag", "lever")
	common.npcAction(user, N.lever, "on")
	common.sound(user, "lever")
	npc:sayOk("You pull the lever. Above the steps, a vent hatch clanks open.", { noEsc = true })
end

part.portal["bh_1100_check1"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "scorched") then
		user:balloonMessage("That patch of wall is scorched black. Something might be hidden behind it.", 4)
	end
end

part.portal["bh_1250talk"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "talk1250") then
		common.radio(user, "Ventilation shaft. The steam bursts will knock you senseless, so time your run.")
	end
end

part.portal["bh_1450talk"] = function(user: User, _portal: Portal)
	if common.state(user) ~= nil and common.once(user, "talk1450") then
		common.radio(user, "This vent runs between the officer's post and the elevator.")
	end
end

part.npc["Npc_1540718"] = function(_npc: Npc, user: User)
	if common.state(user) == nil or common.hiddenRoomOf[user.fieldId] == nil then
		return
	end
	common.npcAction(user, N.hiddenEntrance, "open")
	common.sound(user, "gudolOpen")
	common.once(user, `hid{user.fieldId}`)
	user:message("A section of the scorched wall slides aside. Press Up to slip through.")
end

part.portal["script_out"] = function(user: User, portal: Portal)
	if user.fieldId == F.r1300 then
		core.go(user, F.vent1250, "goto_1300")
		return
	end
	local room = common.hiddenRoomOf[user.fieldId]
	if room == nil or not common.flagged(user, `hid{user.fieldId}`) then
		portal:refuse()
		return
	end
	user:signalInstance("origin", user.fieldId)
	core.go(user, room, "sp")
end

local function radarHint(user: User): string
	if user:questState(S.zone1) ~= 2 then
		if user:quest(Q.moreChips).state == 2 then
			return "The officer's Card Key opens the elevator. He's in the android post past the vent."
		end
		return "This zone's elevator is in the east. The androids carry the security chips we need."
	end
	if user:questState(Q.bomb) ~= 2 then
		return "The container blocks the way east. Wire Bundles and Unstable Batteries, then I build the explosive."
	end
	return "Past the container, an officer with a Card Key, and a security hatch beyond him."
end

part.npc["1540732"] = function(_npc: Npc, user: User)
	if common.state(user) == nil then
		return
	end
	local pick = core.choice(user, N.neinheart, 0, "The radar is running. What do you need?", {
		"Show me the radar.",
		"Where do we go next?",
	})
	if pick == 0 then
		if common.isMazeField(user.fieldId) then
			user:openUI(core.ui.maze)
		else
			core.sayLast(user, N.neinheart, 0, "The radar can't read this area. Step into the maze first.")
		end
		return
	end
	core.sayLast(user, N.neinheart, 0, radarHint(user))
end

part.portal["bh_d1_hid_out1"] = function(user: User, _portal: Portal)
	local origin = core.numberOf(common.state(user), "hidOrigin")
	if common.hiddenRoomOf[origin] ~= F.hidden1 then
		origin = F.r1100
	end
	core.go(user, origin, "hidNpc")
end

part.hooks.zone1 = common.mazeHooks()

return part
