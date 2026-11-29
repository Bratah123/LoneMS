--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act4_common")

local F = common.field
local N = common.npc
local M = common.mob
local K = common.scene
local S = common.step
local U = common.units

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local holdSeconds = 60
local holdTimer = "hold"
local startPortal = 0
local gateFloorY = 28
local walkMs = 2500
local shelterWalkMs = 4500
local crowdWalkMs = 3000

local patrolSpots = {
	{ x = 250, y = 28 },
	{ x = 1000, y = -392 },
	{ x = -900, y = -1112 },
	{ x = 300, y = -1232 },
	{ x = 1050, y = -1652 },
	{ x = 0, y = -2252 },
}

local giantAndroidSpot = { x = 1500, y = -1292 }

local function spawnSiblings(user: User, x: number, y: number)
	core.spawnNpc(user, N.gupiActor, x, y)
	core.spawnNpc(user, N.dolpiActor, x + 70, y)
	core.spawnNpc(user, N.lepiActor, x + 140, y)
end

part.enter["enter_350040000"] = function(user: User, _field: Field)
	if common.seen(user, K.opening) then
		user:message("Walk to the right. Francis said he would leave something there.")
		return
	end
	direction.begin(user)
	user:delay(600)
	user:monologue("\r\n\r\nThe Alliance's counterattack failed. Gelimer saw every move before it was made.")
	user:monologue("\r\nThen a message came from the last person anyone expected: #bFrancis#k, the Black Wings' puppeteer.")
	user:monologue("\r\nIt named a single place. The Scrapyard.", true)
	user:delay(500)
	direction.finish(user)
	common.markSeen(user, K.opening)
	user:message("Walk to the right. Francis said he would leave something there.")
end

part.portal["pt_350040000"] = function(user: User, _portal: Portal)
	if user.fieldId ~= F.gate then
		return
	end
	if common.seen(user, K.letter) then
		core.go(user, F.gateHub)
		return
	end
	core.go(user, F.letter)
end

part.enter["enter_350040001"] = function(user: User, _field: Field)
	if common.seen(user, K.letter) then
		core.go(user, F.gateHub)
		return
	end
	common.talk(user)
	core.me(user, "A letter, pinned to a pile of scrap with a dagger. It has my name on it.")
	core.say(user, N.francis, 0, "Greetings, hero. If you are reading this, you came alone, as I asked. Or you were lucky. Either will do.")
	core.say(user, N.francis, 1, "Black Heaven is no ordinary ship. Its heart is #rLotus#k herself, bound into the machine. What she sees, Gelimer sees.")
	core.say(user, N.francis, 2, "That is how he knew your every move. And those androids that swarmed your Alliance? They were never aboard. He sends them up from this very Scrapyard.")
	core.say(user, N.francis, 0, "Find the road they travel, and you will find your way onto Black Heaven. Do try not to die before then. -F")
	core.me(user, "Francis... Why would he help us now?")
	common.endScene(user)
	common.markSeen(user, K.letter)
	core.go(user, F.gateHub)
end

part.enter["enter_350040002"] = function(user: User, _field: Field)
	if common.seen(user, K.siblings) then
		user:message("Head right, deeper into the Scrapyard.")
		return
	end
	spawnSiblings(user, 420, gateFloorY)
	common.talk(user)
	core.say(user, N.gupi, 0, "There you are! Rah! The Empress sent us after you the moment your message reached Ereve.")
	core.say(user, N.dolpi, 0, "A letter from Francis, of all people. It smells like a trap. That's why there are three of us.")
	core.say(user, N.lepi, 1, "Sorry we're late. Gupi stopped to argue with a broken vending machine.")
	core.me(user, "I'm glad you're here. Francis says the androids are sent up to Black Heaven from somewhere in this place.")
	core.say(user, N.gupi, 1, "Then we find that somewhere. Move out!")
	common.endScene(user)
	common.markSeen(user, K.siblings)
	user:message("Head right, deeper into the Scrapyard.")
end

part.portal["ptout_350040000"] = function(user: User, _portal: Portal)
	core.go(user, F.drop)
end

part.enter["enter_350040010"] = function(user: User, _field: Field)
	direction.begin(user)
	user:setVanish(true)
	user:delay(500)
	user:monologue("\r\n\r\nPast the gate, the Scrapyard opens into a canyon of broken machines.")
	user:monologue("\r\nSomewhere below, something is still moving.", true)
	user:delay(500)
	user:setVanish(false)
	common.chain(user, "path")
end

part.enter["enter_350040020"] = function(user: User, _field: Field)
	common.follow(user)
	if common.seen(user, K.maze) then
		user:message("Find a way through the junk to the far right.")
		return
	end
	common.talk(user)
	core.say(user, N.dolpi, 0, "Heads down. The androids out there are searching for something.")
	core.say(user, N.lepi, 0, "Someone, I think. I heard them say a runaway android slipped its leash.")
	core.say(user, N.gupi, 0, "Then we stay out of their way. Over the junk heaps, across the gap, and up the Unholy Path.")
	common.endScene(user)
	common.markSeen(user, K.maze)
	user:message("Find a way through the junk to the far right.")
end

part.portal["out_350040020"] = function(user: User, _portal: Portal)
	user:balloonMessage("That's the Unholy Path ahead. Surveillance Androids watch every ledge.", 4)
end

part.portal["pt_350040020"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.maze then
		portal:refuse()
		return
	end
	common.next(user, "stealth")
end

local function recordStealthFailures(user: User, state: { [string]: any }): boolean
	local pending = core.numberOf(state, "caughtPending")
	if pending <= 0 then
		return false
	end
	for _ = 1, pending do
		core.addFailure(user, common.stealthKind)
	end
	user:signalInstance("caughtRecorded", pending)
	return true
end

local function offerUnseenPath(user: User): boolean
	if core.failures(user, common.stealthKind) < core.failuresBeforeStealthBypass then
		return false
	end
	common.talk(user)
	local take = core.ask(user, N.dolpi, 1, "They keep spotting us. There's a longer way up, along the old cables, where the androids never look. Want to take it?")
	common.endScene(user)
	if take then
		core.go(user, F.unseen)
		return true
	end
	return false
end

local function stealthBriefing(user: User)
	if common.seen(user, K.stealth) then
		return
	end
	common.talk(user)
	core.say(user, N.dolpi, 0, "Surveillance Androids. If one of them so much as brushes against us, the whole Scrapyard will know.")
	core.say(user, N.gupi, 0, "Don't fight them. You can't. Stay out of their sight and keep climbing.")
	core.say(user, N.lepi, 1, "The springboards will throw you up to the next ledge. Try not to scream.")
	common.endScene(user)
	common.markSeen(user, K.stealth)
end

part.enter["enter_350040030"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	common.follow(user)
	local caughtAgain = recordStealthFailures(user, state)
	stealthBriefing(user)
	if caughtAgain or not core.flagOf(state, "bypassAsked") then
		if core.failures(user, common.stealthKind) >= core.failuresBeforeStealthBypass then
			user:signalInstance("bypassAsked")
		end
		if offerUnseenPath(user) then
			return
		end
	end
	user:message("Climb to the top of the Unholy Path without touching a Surveillance Android.")
end

part.enter["enter_350040031"] = function(user: User, _field: Field)
	common.follow(user)
	user:balloonMessage("No androids watch this route. Climb the old cables to the top.", 4)
end

part.portal["talk_350040030"] = function(user: User, _portal: Portal)
	user:balloonMessage("Psst! One of them is turning this way. Wait until it walks off.", 4)
end

part.portal["talk2_350040030"] = function(user: User, _portal: Portal)
	user:balloonMessage("Halfway there. Whatever you do, don't look down.", 4)
end

part.portal["pt_jumpSound"] = function(user: User, _portal: Portal)
	common.sound(user, "swing1")
end

part.portal["pt_350040030"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.unholy and user.fieldId ~= F.unseen then
		portal:refuse()
		return
	end
	core.go(user, F.highPathWalk)
end

part.enter["enter_350040040"] = function(user: User, _field: Field)
	common.follow(user)
	direction.begin(user)
	user:forcedInput("right")
	user:delay(walkMs)
	user:forcedInput("none")
	direction.finish(user)
	common.talk(user)
	core.say(user, N.gupi, 1, "We made it past them! Rah!")
	core.say(user, N.lepi, 0, "Um. Do you hear that? That clanking. Lots of clanking.")
	common.endScene(user)
	common.chain(user, "highpath")
end

local function holdBriefing(user: User)
	common.talk(user)
	core.say(user, N.dolpi, 1, "Bomber Androids, from every side! And there's a giant one leading them!")
	core.say(user, N.gupi, 0, "Back to back! Keep away from that big one's eye. The beam hurts!")
	core.say(user, N.lepi, 0, "I'll look for a way out. Just hold them for one minute!")
	common.endScene(user)
end

part.enter["enter_350040041"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	common.follow(user)
	if core.flagOf(state, "holdDone") then
		core.go(user, F.androidCrowd)
		return
	end
	if core.flagOf(state, "holdFailed") or core.flagOf(state, "holdRunning") then
		common.talk(user)
		core.say(user, N.gupi, 0, "That was close. Catch your breath... Here they come again!")
		common.endScene(user)
		core.go(user, F.highDefense)
		return
	end
	if not common.seen(user, K.highPath) then
		holdBriefing(user)
		common.markSeen(user, K.highPath)
	end
	core.go(user, F.highDefense)
end

part.enter["enter_350040050"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil or core.flagOf(state, "holdDone") then
		return
	end
	user:removeFollowers()
	user:showClock(common.remaining(state, "holdDeadline", holdSeconds))
	user:balloonMessage("Hold out for one minute!", 3)
end

part.enter["enter_350040080"] = function(user: User, _field: Field)
	common.follow(user)
	common.talk(user)
	core.say(user, N.oneEyeRefuge, 0, "Psst! Squishies! Yes, you! Over here, quick, before the next patrol comes by!")
	core.say(user, N.dolpi, 1, "An android... is helping us?")
	core.say(user, N.oneEyeRefuge, 0, "Stand still, look rusty, and follow me. Down and to the left!")
	common.endScene(user)
	direction.begin(user)
	user:forcedInput("left")
	user:delay(crowdWalkMs)
	user:forcedInput("none")
	core.go(user, F.shelterWalk)
end

part.portal["enter_350040090"] = function(user: User, _portal: Portal)
	core.go(user, F.shelterWalk)
end

part.enter["enter_350040090"] = function(user: User, _field: Field)
	common.follow(user)
	direction.begin(user)
	user:forcedInput("left")
	user:delay(shelterWalkMs)
	user:forcedInput("none")
	direction.finish(user)
	common.talk(user)
	core.say(user, N.oneEyeRefuge, 0, "Almost there. The safest scrap heap in the whole Scrapyard, and it's all mine. Well, ours.")
	common.endScene(user)
	core.finishStep(user, S.encounter, U.encounter)
	common.chain(user, "refuge")
end

local function spawnPatrols(instance: Instance)
	common.spawnOnce(instance, F.unholy, M.surveillance, patrolSpots)
end

part.hooks.stealth = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId == F.unholy then
			spawnPatrols(instance)
		end
	end,
	onBanMap = function(instance: Instance, characterId: number, mobTemplateId: number, fieldId: number): boolean
		if mobTemplateId ~= M.surveillance or fieldId ~= F.unholy then
			return false
		end
		if not common.freshBan(instance, characterId) then
			return true
		end
		local state = instance.state
		state.caught = core.numberOf(state, "caught") + 1
		state.caughtPending = core.numberOf(state, "caughtPending") + 1
		instance:message(characterId, "A Surveillance Android spotted you! You slip back to the bottom of the Unholy Path.")
		instance:warp(characterId, F.unholy, startPortal)
		return true
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		local state = instance.state
		if name == "caughtRecorded" and type(a) == "number" then
			state.caughtPending = math.max(0, core.numberOf(state, "caughtPending") - a)
		elseif name == "bypassAsked" then
			state.bypassAsked = true
		end
	end,
}

part.hooks.highpath = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.highDefense and state.holdDone ~= true and state.holdRunning ~= true then
			state.holdRunning = true
			state.holdFailed = false
			state.holdDeadline = os.time() + holdSeconds
			instance:setTimer(holdTimer, holdSeconds)
			common.spawnOnce(instance, F.highDefense, M.giantAndroid, { giantAndroidSpot })
		elseif fieldId == F.highPathHub and state.holdRunning == true then
			state.holdRunning = false
			state.holdFailed = true
			state.holdDeadline = nil
			instance:cancelTimer(holdTimer)
			instance:message(user.id, "You were driven back. Return to the fight when you're ready.")
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if name ~= holdTimer or state.holdRunning ~= true then
			return
		end
		state.holdRunning = false
		state.holdDone = true
		state.holdDeadline = nil
		common.tell(instance, F.highDefense, "A hatch in the scrap swings open below you...")
		common.warpLiving(instance, F.highDefense, F.androidCrowd)
	end,
}

return part
