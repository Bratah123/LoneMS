--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act5_lower_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.scene
local W = common.follower

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	reactor = {} :: { [string]: (User, Reactor) -> () },
	hooks = {} :: { [string]: core.Hooks },
}

local liftRideMs = 2500
local leverPullMs = 1500
local documentMs = 3000
local memoryMs = 4000
local darkMs = 1500
local cinematicMs = 3000
local pulverizerDropMs = 3000
local maxAimTries = 5
local rideSeconds = 120
local debrisSeconds = 2
local rideTimer = "ride"
local debrisTimer = "debris"
local mazeArea = "D7_Z77"
local d7FloorY = 149
local labFloorY = 116
local coreTopFloorY = -24

local d7Order = { F.cargoOne, F.leverRoom, F.cargoTwo, F.claudineRoom, F.athenaRoom, F.cargoThree }

local cells: { [number]: { x: number, y: number } } = {
	[F.cargoOne] = { x = 0, y = 2 },
	[F.leverRoom] = { x = 1, y = 2 },
	[F.cargoTwo] = { x = 2, y = 2 },
	[F.claudineRoom] = { x = 3, y = 2 },
	[F.athenaRoom] = { x = 4, y = 2 },
	[F.cargoThree] = { x = 4, y = 1 },
}

local cargoGoals: { [number]: number } = {
	[F.cargoOne] = 11,
	[F.cargoTwo] = 10,
	[F.cargoThree] = 11,
}

local revivingXenoroids = { 8240091, 8240093 }

local d7Followers = { W.neinheart, W.claudine, W.athena }
local liftFollowers = { W.athena }

local function indexOf(fieldId: number): number?
	return table.find(d7Order, fieldId)
end

local function cargoCleared(user: User): boolean
	if cargoGoals[user.fieldId] == nil then
		return true
	end
	if core.flagOf(common.state(user), `clear{user.fieldId}`) then
		return true
	end
	return user.field:mobCount() == 0
end

local function forward(user: User, fieldId: number, portal: string?)
	if portal ~= nil then
		user:signalInstance("resume", fieldId, portal)
	else
		user:signalInstance("resume", fieldId)
	end
	core.go(user, fieldId, portal)
end

part.enter["enter_350056009"] = function(user: User, _field: Field)
	direction.begin(user)
	user:delay(liftRideMs)
	common.done(user)
	common.escort(user, d7Followers)
	if not common.seen(user, S.d7) then
		common.talk(user)
		core.say(user, N.neinheart, 0, "D7. The cargo holds. If Gelimer is building bombs, this is where he keeps them.")
		core.say(user, N.athena, 0, "Xenoroids on guard. Mass-produced, but they hit hard. Stay sharp.")
		core.say(user, N.claudine, 4, "And somewhere past all this is his lab. I can't wait to see what he hides in there.")
		common.done(user)
		common.markSeen(user, S.d7)
	end
	core.go(user, F.d7Hub)
end

part.enter["enter_350058000"] = function(user: User, _field: Field)
	common.escort(user, d7Followers)
	if common.questDone(user, Q.gasMask) and core.flagOf(common.state(user), `clear{F.cargoThree}`) then
		common.nextAfterGap(user, "lab")
		return
	end
	user:message("Fight through the cargo holds of D7 to reach Gelimer's lab.")
end

part.portal["pt_350058000"] = function(user: User, _portal: Portal)
	local state = common.state(user)
	if state ~= nil and type(state.resumeField) == "number" and indexOf(state.resumeField) ~= nil then
		core.go(user, state.resumeField)
		return
	end
	core.go(user, F.cargoOne)
end

local leverX = -560
local claudineX = -430
local athenaX = -420

local function leverScene(user: User)
	if common.questDone(user, Q.lever) then
		return
	end
	common.talk(user)
	core.spawnNpc(user, N.lever, leverX, d7FloorY)
	common.npcAction(user, N.lever, "hit")
	common.sound(user, "lever")
	user:delay(leverPullMs)
	common.npcAction(user, N.lever, "broken")
	user.field:setTaggedObjectVisible("down", true, true)
	common.sound(user, "metaldown")
	core.say(user, N.neinheart, 0, "The lever lowered the cargo lift. And snapped off in your hand. Well done.")
	common.finishQuest(user, Q.lever)
	common.done(user)
end

local function aimScene(user: User, speaker: number, intro: string, question: string, options: { string }, right: number, miss: string, hit: string)
	common.talk(user)
	core.say(user, speaker, 0, intro)
	for _ = 1, maxAimTries do
		local pick = core.choice(user, speaker, 0, question, options)
		if pick == right then
			break
		end
		core.say(user, speaker, 1, miss)
	end
	common.sound(user, "switch_push")
	user.field:setTaggedObjectVisible("down", true, true)
	common.sound(user, "metaldown")
	core.say(user, speaker, 2, hit)
	common.done(user)
end

local function claudineScene(user: User)
	if common.questDone(user, Q.claudine) then
		return
	end
	core.spawnNpc(user, N.claudineActor, claudineX, d7FloorY)
	aimScene(
		user,
		N.claudine,
		"There's a switch on the far side of this hold. I can hit it from here, but you'll have to be my eyes.",
		"Where do I aim?",
		{ "Up at the pipes on the ceiling", "The panel behind the crates on the right", "Down into the pit" },
		1,
		"Nothing there but rust and cobwebs. Look again.",
		"Bullseye. When a thief wants something, she gets it."
	)
	common.finishQuest(user, Q.claudine)
	core.removeNpc(user, N.claudineActor)
end

local function athenaScene(user: User)
	if common.questDone(user, Q.athena) then
		return
	end
	core.spawnNpc(user, N.athenaActor, athenaX, d7FloorY)
	aimScene(
		user,
		N.athena,
		"That platform up there hangs from cables. Find where the knots cross and I'll cut it loose.",
		"Where do the knots cross?",
		{ "Where the two left cables meet", "The knot just above the target board", "The ring on the far right" },
		1,
		"That one holds nothing. Look where the cables come together.",
		"An expert archer always hits her target. The platform's down."
	)
	common.finishQuest(user, Q.athena)
	core.removeNpc(user, N.athenaActor)
end

local function gasMaskScene(user: User)
	if common.questDone(user, Q.gasMask) then
		return
	end
	core.record(user, Q.gasMask, "on", "1")
	common.talk(user)
	core.say(user, N.neinheart, 0, "Gas masks. The corridor ahead must be flooded with Gelimer's poison. Put one on and keep it on.")
	common.finishQuest(user, Q.gasMask)
	common.done(user)
end

local function enterD7Room(user: User)
	common.escort(user, d7Followers)
	local cell = cells[user.fieldId]
	if cell ~= nil then
		core.maze(user, mazeArea, cell.x, cell.y)
	end
	local fieldId = user.fieldId
	if fieldId == F.leverRoom then
		if common.questDone(user, Q.lever) then
			user.field:setTaggedObjectVisible("down", true)
		else
			core.spawnNpc(user, N.lever, leverX, d7FloorY)
			user:message("Find the lever in the middle of the hold.")
		end
	elseif fieldId == F.claudineRoom then
		if common.questDone(user, Q.claudine) then
			user.field:setTaggedObjectVisible("down", true)
		else
			user:message("The switch is out of reach. Walk to the middle of the hold and let Claudine help.")
		end
	elseif fieldId == F.athenaRoom then
		if common.questDone(user, Q.athena) then
			user.field:setTaggedObjectVisible("down", true)
		else
			user:message("A platform hangs high above. Walk to the middle of the hold and let Athena help.")
		end
	elseif fieldId == F.cargoThree then
		if core.flagOf(common.state(user), `clear{F.cargoThree}`) then
			core.record(user, Q.gasMask, "on", "1")
		end
		user:message("Clear the Xenoroids, then take a gas mask from the rack.")
	else
		user:message("Defeat the Xenoroids guarding this hold.")
	end
end

part.enter["enter_bhD7"] = function(user: User, _field: Field)
	enterD7Room(user)
end

part.portal["pt_q33247"] = function(user: User, _portal: Portal)
	if common.questDone(user, Q.lever) then
		return
	end
	core.record(user, Q.lever, "on", "1")
	core.spawnNpc(user, N.lever, leverX, d7FloorY)
	if core.ask(user, N.neinheart, 0, "That lever should lower the cargo lift. Pull it?") then
		leverScene(user)
	end
end

part.portal["pt_q33248"] = function(user: User, _portal: Portal)
	if common.questDone(user, Q.claudine) then
		return
	end
	core.record(user, Q.claudine, "on", "1")
	claudineScene(user)
end

part.portal["pt_q33249"] = function(user: User, _portal: Portal)
	if common.questDone(user, Q.athena) then
		return
	end
	core.record(user, Q.athena, "on", "1")
	athenaScene(user)
end

part.quest[Q.lever] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId == F.leverRoom then
			leverScene(user)
		end
	end,
}

part.quest[Q.claudine] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId == F.claudineRoom then
			claudineScene(user)
		end
	end,
}

part.quest[Q.athena] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId == F.athenaRoom then
			athenaScene(user)
		end
	end,
}

part.quest[Q.gasMask] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId == F.cargoThree then
			gasMaskScene(user)
		end
	end,
}

local lookLines: { [string]: string } = {
	pt_lookup = "Something dangles from the ceiling far above.",
	pt_switch = "A switch glints on the far wall, well out of reach.",
}

part.portal["bhnone"] = function(user: User, portal: Portal)
	local line = lookLines[portal.name]
	if line ~= nil then
		user:balloonMessage(line, 3)
	end
end

part.portal["bhD7_block"] = function(user: User, _portal: Portal)
	user:teleport("sp")
end

local roomGates: { [number]: { quest: number?, text: string } } = {
	[F.cargoOne] = { text = "Xenoroids still guard this hold." },
	[F.leverRoom] = { quest = Q.lever, text = "The cargo lift is still up. Find the lever." },
	[F.cargoTwo] = { text = "Xenoroids still guard this hold." },
	[F.claudineRoom] = { quest = Q.claudine, text = "The way on is still blocked. Claudine can reach the switch." },
	[F.athenaRoom] = { quest = Q.athena, text = "The platform still hangs out of reach. Athena can cut it down." },
	[F.cargoThree] = { text = "Xenoroids still guard this hold." },
}

local function signalCleared(user: User)
	if cargoGoals[user.fieldId] ~= nil and not core.flagOf(common.state(user), `clear{user.fieldId}`) then
		user:signalInstance("clear", user.fieldId)
	end
end

part.portal["next_bhD7"] = function(user: User, portal: Portal)
	local index = indexOf(user.fieldId)
	local gate = roomGates[user.fieldId]
	if index == nil or gate == nil then
		portal:refuse()
		return
	end
	if not cargoCleared(user) then
		user:message(gate.text)
		portal:refuse()
		return
	end
	signalCleared(user)
	local questId = gate.quest
	if questId ~= nil and not common.questDone(user, questId) then
		user:message(gate.text)
		portal:refuse()
		return
	end
	if user.fieldId == F.cargoThree then
		gasMaskScene(user)
		common.next(user, "lab")
		return
	end
	forward(user, d7Order[index + 1], "pt_out")
end

part.portal["leave_bhD7"] = function(user: User, portal: Portal)
	local index = indexOf(user.fieldId)
	if index == nil then
		portal:refuse()
		return
	end
	if index == 1 then
		core.go(user, F.d7Hub, "in00")
		return
	end
	core.go(user, d7Order[index - 1], "pt_next")
end

part.hooks.cargo = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if cargoGoals[fieldId] == nil then
			return
		end
		local field = instance:field(fieldId)
		if field ~= nil then
			field:setMobRespawn(false)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, _killerId: number, _mobId: number)
		local goal = cargoGoals[fieldId]
		local state = instance.state
		if goal == nil or state[`clear{fieldId}`] == true or table.find(revivingXenoroids, templateId) ~= nil then
			return
		end
		local kills = core.numberOf(state, `kills{fieldId}`) + 1
		state[`kills{fieldId}`] = kills
		if kills >= goal then
			state[`clear{fieldId}`] = true
			common.tell(instance, fieldId, "The last Xenoroid falls. The hold is clear.")
			if fieldId == F.cargoThree then
				for _, id in common.fieldUsers(instance, fieldId) do
					instance:setQuestEx(id, Q.gasMask, "on", "1")
				end
			end
		end
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, b: any, _c: any, _d: any)
		local state = instance.state
		if name == "resume" and type(a) == "number" then
			state.resumeField = a
			state.resumePortal = if type(b) == "string" then b else nil
		elseif name == "clear" and type(a) == "number" and cargoGoals[a] ~= nil then
			state[`clear{a}`] = true
		end
	end,
}

part.enter["enter_350058500"] = function(user: User, _field: Field)
	if common.questDone(user, Q.lightSwitch) then
		common.nextAfterGap(user, "lablift")
		return
	end
	common.escort(user, d7Followers)
	if not common.seen(user, S.gas) then
		common.talk(user)
		core.say(user, N.neinheart, 1, "Masks on, everyone. Gelimer's lab is at the end of this corridor.")
		core.say(user, N.athena, 2, "This gas... It reeks of the poison that withered the forests near Ellinia.")
		common.done(user)
		common.markSeen(user, S.gas)
	end
	user:message("Walk through the gas to Gelimer's lab.")
end

part.portal["pt_350058500"] = function(user: User, _portal: Portal)
	if common.questDone(user, Q.lightSwitch) then
		core.go(user, F.labDark)
		return
	end
	if common.questDone(user, Q.document1) then
		core.go(user, F.labAfter)
		return
	end
	core.go(user, F.lab)
end

local martiniX = 500

local function martiniScene(user: User)
	if common.questDone(user, Q.martini) then
		return
	end
	core.spawnNpc(user, N.martini, martiniX, labFloorY, true)
	common.talk(user)
	core.plain(user, N.martini, "Cough... cough... You came... The Alliance... finally...")
	core.say(user, N.neinheart, 1, "Admiral Martini! Don't move, we will get you out of here.")
	core.plain(user, N.martini, "Too late for me... Gelimer filled the lab with gas when I tried to stop him. Fifty years I followed that madman...")
	core.plain(user, N.martini, "His papers... on the desk. Read them. Right to left, the way he wrote them. You must know what he plans...")
	common.npcAction(user, N.martini, "dying")
	user:delay(darkMs)
	common.npcAction(user, N.martini, "dead")
	core.say(user, N.claudine, 0, "He's gone.")
	core.say(user, N.neinheart, 0, "Rest, Admiral. We will finish what you started.")
	common.finishQuest(user, Q.martini)
	common.done(user)
	user:message("Read Gelimer's documents from right to left.")
end

part.enter["enter_350058600"] = function(user: User, _field: Field)
	if common.questDone(user, Q.document1) then
		core.go(user, F.labAfter)
		return
	end
	common.escort(user, d7Followers)
	martiniScene(user)
end

part.quest[Q.martini] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId == F.lab then
			martiniScene(user)
		end
	end,
}

local function readDocument(user: User, npcId: number, lines: { string })
	common.talk(user)
	core.still(user, "docu", documentMs)
	for _, line in lines do
		core.plain(user, npcId, line)
	end
	common.done(user)
end

local function documentQuest(questId: number, previous: number, npcId: number, lines: { string }, after: ((User) -> ())?): core.QuestScripts
	return {
		s = function(_npc: Npc, user: User, quest: Quest)
			if quest.state == 2 or not common.questDone(user, previous) then
				return
			end
			readDocument(user, npcId, lines)
			common.finishQuest(user, questId)
			if after ~= nil then
				after(user)
			end
		end,
	}
end

part.quest[Q.document1] = documentQuest(Q.document1, Q.martini, 1540725, {
	"#bGelimer's notes, sheet one.#k The Seal Stones that bind the Black Mage weaken as their keepers fall.",
	"The stone beneath Ereve is the strongest of them. Destroy the Empress's will, and the stone will crack on its own.",
}, function(user: User)
	core.go(user, F.memory)
end)

part.quest[Q.document2] = documentQuest(Q.document2, Q.document1, 1540726, {
	"#bGelimer's notes, sheet two.#k Subject Lotus channels the Wing Master's power without burning out.",
	"Bound to the core, he will drive Black Heaven for as long as he draws breath. Longer, if I am careful.",
})

part.quest[Q.document3] = documentQuest(Q.document3, Q.document2, 1540727, {
	"#bGelimer's notes, sheet three. Top confidential.#k Retoxin: a gas that rots both flesh and will.",
	"Dropped from Black Heaven, one shell will empty a city. The marks on the lab floor show where they will fall.",
}, function(user: User)
	user:message("Use the Lab Light Switch to see the marks on the floor.")
end)

part.enter["enter_350058602"] = function(user: User, _field: Field)
	direction.begin(user)
	user:blind(true, 160, 0, 0, 0, darkMs)
	user:monologue("\r\n\r\nFar away, beneath the Empress's garden in Ereve, a Seal Stone hums softly.")
	user:monologue("\r\nGelimer's notes say it is the last thing standing between Maple World and the Black Mage.", true)
	user:delay(memoryMs)
	user:blind(false, 0, 0, 0, 0, darkMs)
	core.go(user, F.labAfter)
end

part.enter["enter_350058603"] = function(user: User, _field: Field)
	if common.questDone(user, Q.lightSwitch) then
		core.go(user, F.labDark)
		return
	end
	common.escort(user, d7Followers)
	if not common.questDone(user, Q.document3) then
		user:message("Keep reading Gelimer's documents from right to left.")
	else
		user:message("Use the Lab Light Switch.")
	end
end

local function lightSwitchScene(user: User)
	common.talk(user)
	common.sound(user, "mOff")
	user:blind(true, 200, 0, 0, 0, darkMs)
	user:delay(darkMs)
	core.say(user, N.claudine, 3, "The floor plan glows in the dark... These marks are all over Maple World. Henesys. Ellinia. Ereve.")
	core.say(user, N.neinheart, 1, "The Retoxin drops. Gelimer means to rain poison on every town at once.")
	common.done(user)
	common.finishQuest(user, Q.lightSwitch)
	core.go(user, F.labDark)
end

part.quest[Q.lightSwitch] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 or not common.questDone(user, Q.document3) then
			return
		end
		lightSwitchScene(user)
	end,
}

part.enter["enter_350058601"] = function(user: User, _field: Field)
	if not common.questDone(user, Q.lightSwitch) then
		core.go(user, F.labAfter)
		return
	end
	user:blind(false, 0, 0, 0, 0, darkMs)
	common.talk(user)
	core.say(user, N.neinheart, 0, "This map has to reach the Empress, and the Alliance has to prepare every town for the gas. Claudine and I will take it back.")
	core.say(user, N.claudine, 1, "Don't look at me like that. Somebody has to keep him from getting lost on the way.")
	core.say(user, N.athena, 0, "Then I go with you to the core. Gelimer won't escape both of us.")
	common.done(user)
	user:removeFollowers()
	common.escort(user, liftFollowers)
	common.next(user, "lablift")
end

part.enter["enter_350058700"] = function(user: User, _field: Field)
	common.escort(user, liftFollowers)
	user:message("Take the elevator up to the core.")
end

part.portal["pt_350058700"] = function(user: User, _portal: Portal)
	core.go(user, F.elevator)
end

part.enter["enter_350058800"] = function(user: User, _field: Field)
	common.escort(user, liftFollowers)
	local state = common.state(user)
	local remaining = rideSeconds
	if state ~= nil and type(state.rideDeadline) == "number" then
		remaining = math.max(1, state.rideDeadline - os.time())
	end
	user:showClock(remaining)
	if not common.seen(user, S.ride) then
		core.voice(user, "gel/5_2/3")
		user:message("Gelimer: Going up? Then let me make the ride memorable! Drop the junk on them!")
		user:balloonMessage("Debris! Dodge it, and don't waste your potions!", 4)
		common.markSeen(user, S.ride)
	end
	user:message("Dodge the falling debris until the elevator reaches the top. Only one potion works in here.")
end

type Debris = { type: number, damage: number, radius: number }

local debrisKinds: { Debris } = {
	{ type = 48, damage = 10, radius = 36 },
	{ type = 49, damage = 20, radius = 51 },
	{ type = 50, damage = 30, radius = 65 },
}
local debrisPerWave = 3
local debrisLeftX = -210
local debrisRightX = 210
local debrisTopY = -647
local debrisDistance = 645
local debrisSpeed = 300
local debrisSpreadMs = 1900

local function dropDebris(instance: Instance)
	local atoms = {}
	for index = 1, debrisPerWave do
		local kind = debrisKinds[math.random(1, #debrisKinds)]
		atoms[index] = {
			type = kind.type,
			x = math.random(debrisLeftX, debrisRightX),
			y = debrisTopY,
			speed = debrisSpeed,
			speedFactor = 1,
			radius = kind.radius,
			damagePercent = kind.damage,
			delay = math.random(0, debrisSpreadMs),
			distance = debrisDistance,
			angle = 0,
		}
	end
	instance:createObstacleAtoms(F.elevator, atoms)
end

local function stopRide(instance: Instance)
	local state = instance.state
	state.riding = false
	state.rideDeadline = nil
	instance:cancelTimer(rideTimer)
	instance:cancelTimer(debrisTimer)
	if instance:field(F.elevator) ~= nil then
		instance:clearObstacleAtoms(F.elevator)
	end
end

part.hooks.ride = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.elevatorDeck then
			if state.riding == true and #common.fieldUsers(instance, F.elevator) == 0 then
				stopRide(instance)
			end
			return
		end
		if fieldId ~= F.elevator or state.riding == true then
			return
		end
		state.riding = true
		state.rideDeadline = os.time() + rideSeconds
		instance:setTimer(rideTimer, rideSeconds)
		instance:setTimer(debrisTimer, debrisSeconds)
		dropDebris(instance)
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if state.riding ~= true then
			return
		end
		if name == debrisTimer then
			dropDebris(instance)
			instance:setTimer(debrisTimer, debrisSeconds)
			return
		end
		if name ~= rideTimer then
			return
		end
		stopRide(instance)
		local field = instance:field(F.elevator)
		if field == nil then
			return
		end
		for _, entry in field:users() do
			if entry.alive then
				instance:warp(entry.id, F.coreTop, 0)
			end
		end
	end,
}

local function endScene(user: User)
	core.spawnNpc(user, N.athenaFalling, 260, coreTopFloorY, true)
	common.talk(user)
	core.say(user, N.athena, 0, "We made it. The core is right past that door.")
	core.voice(user, "gel/5_2/4")
	core.say(user, N.gelimer, 0, "Hehehe! So close! But the doors close at midnight, and it's midnight now! Catch!")
	core.spawnNpc(user, N.fallingPulverizer, 160, coreTopFloorY)
	common.npcAction(user, N.fallingPulverizer, "drop")
	common.sound(user, "crusherMove")
	user:tremble(true, 0, 3)
	core.say(user, N.athena, 2, "Look out!")
	common.npcAction(user, N.athenaFalling, "fall")
	user:delay(pulverizerDropMs)
	core.cinematic(user, "helenafall_back", cinematicMs)
	core.cinematic(user, "helenafall", cinematicMs)
	user:delay(cinematicMs)
	core.me(user, "Athena!")
	user:removeFollowers()
	core.removeNpc(user, N.athenaFalling)
	user:monologue("\r\n\r\nAthena Pierce is gone, swallowed by the shaft.")
	user:monologue("\r\nAlone, you stand before the core of Black Heaven.", true)
	common.done(user)
	local alreadyCleared = user:questState(core.actQuest(common.number)) == 2
	core.finishAct(user, common.number, common.step.clear)
	if not alreadyCleared then
		core.exp(user, common.units.clear)
	end
	core.go(user, core.hub)
end

part.enter["enter_350058850"] = function(user: User, _field: Field)
	if user:questState(core.actQuest(common.number)) == 2 then
		user:message("The core waits beyond the door. Moco can take you back to the Conference Room.")
		return
	end
	endScene(user)
end

part.portal["pt_350058850"] = function(user: User, _portal: Portal)
	if user:questState(core.actQuest(common.number)) == 2 then
		core.go(user, core.hub)
		return
	end
	endScene(user)
end

return part
