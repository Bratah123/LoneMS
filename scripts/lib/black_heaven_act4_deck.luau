--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act4_common")

local F = common.field
local N = common.npc
local M = common.mob
local Q = common.quest
local R = common.recordKey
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

local boardSeconds = 60
local boardTimer = "board"
local obstacleFallbackSeconds = 180
local obstacleTimerPrefix = "obstacles"
local chaseSeconds = 90
local chaseTimer = "chase"
local deckFloorY = -119
local aboveDeckY = 2
local hospitalFloorY = 56
local demolishizerSpot = { x = 2066, y = -119 }
local secretPathStart = 6
local pulverizerAppearMs = 2400
local flareMs = 2500

local deckNext: { [number]: number } = {
	[F.officers] = F.deck1,
	[F.deck1] = F.deck2,
	[F.deck2] = F.deck3,
	[F.deck3] = F.deck4,
	[F.deck4] = F.deck5,
	[F.deck5] = F.deck6,
	[F.deck6] = F.deck7,
	[F.deck8] = F.deck9,
	[F.deck9] = F.flare,
}

local ridingDecks: { [number]: boolean } = {
	[F.deck8] = true,
	[F.deck9] = true,
}

local guardSpots = {
	{ x = -250, y = 60 },
	{ x = 600, y = 60 },
	{ x = 1500, y = 60 },
	{ x = 520, y = -153 },
}

local function obstaclesLeft(field: Field): number
	local left = 0
	for _, mobId in common.deckObstacles do
		left += field:mobCount(mobId)
	end
	return left
end

part.enter["enter_350042002"] = function(user: User, _field: Field)
	if common.seen(user, K.deck) then
		user:message("Fight your way across the deck.")
		return
	end
	common.talk(user)
	core.me(user, "I'm aboard. Now I need to find a way to signal the Alliance... and stay alive while I do it.")
	common.endScene(user)
	common.markSeen(user, K.deck)
	user:message("Fight your way across the deck. Defeat every enemy to move on.")
end

local deckLines: { [number]: string } = {
	[F.officers] = "Black Wing Officers! So much for blending in.",
	[F.deck3] = "Dargoth? You again?! Didn't I leave you in Verne Mine?",
	[F.deck6] = "Eleanor the Black Witch, guarding the deck herself...",
}

local function deckEnter(user: User, _field: Field)
	local line = deckLines[user.fieldId]
	if line ~= nil then
		user:balloonMessage(line, 4)
	end
	user:message("Defeat every enemy on this deck to move on.")
end

for _, fieldId in { F.officers, F.deck1, F.deck2, F.deck3, F.deck4, F.deck5, F.deck6 } do
	part.enter[`enter_{fieldId}`] = deckEnter
end

part.enter["enter_350042400"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	if core.flagOf(state, "demolished") then
		core.spawnNpc(user, N.demolishizerBody, demolishizerSpot.x, demolishizerSpot.y)
		user:message("The Demolishizer is down. Talk to its body to climb aboard.")
		return
	end
	common.talk(user)
	core.me(user, "That's a Demolishizer, the walking siege engine. If I could take it down... maybe I could drive it.")
	common.endScene(user)
	user:message("Defeat the Demolishizer.")
end

part.npc["georg_space_input"] = function(_npc: Npc, user: User)
	if user.fieldId ~= F.deck7 then
		return
	end
	local state = common.state(user)
	if not core.flagOf(state, "demolished") and not user.isTester then
		return
	end
	common.talk(user)
	core.me(user, "The hatch is jammed, but it's still open a crack. If I pry it loose...")
	common.endScene(user)
	if not common.retryInput(user, 0, "The hatch is still stuck. Keep prying?") then
		return
	end
	user:signalInstance("boarded")
	core.go(user, F.deck8)
end

part.portal["bhDeck_next"] = function(user: User, portal: Portal)
	local nextField = deckNext[user.fieldId]
	if nextField == nil then
		portal:refuse()
		return
	end
	if ridingDecks[user.fieldId] then
		local left = obstaclesLeft(user.field)
		if left > 0 then
			user:message(`{left} obstacles still block the way. Smash them with Drill Rush (Ctrl).`)
			portal:refuse()
			return
		end
	else
		local left = user.field:mobCount()
		if left > 0 then
			user:message(`{left} enemies are still on this deck.`)
			portal:refuse()
			return
		end
	end
	core.go(user, nextField)
end

part.enter["enter_350042450"] = function(user: User, _field: Field)
	if common.seen(user, K.riding) then
		user:message("Smash every obstacle with Drill Rush (Ctrl), then move on.")
		return
	end
	common.talk(user)
	core.me(user, "I'm in! The controls are simple enough. Ctrl to drill...")
	core.me(user, "Those Barrier Demolishers and the artillery hold the deck shut. Only the drill can break them. Let's make some noise!")
	common.endScene(user)
	common.markSeen(user, K.riding)
	core.record(user, Q.destroy, R.tremble, "1")
	user:message("Smash every obstacle with Drill Rush (Ctrl), then move on.")
end

local function completeDestroy(user: User)
	core.complete(user, Q.destroy)
end

part.enter["enter_350042500"] = function(user: User, _field: Field)
	if user:questState(Q.destroy) ~= 2 then
		completeDestroy(user)
	end
	user:message("Keep drilling. Break every obstacle on the last stretch of deck.")
end

part.quest[Q.destroy] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.talk(user)
		core.me(user, "Nothing on this deck can stand up to a Demolishizer. Destroy!")
		common.endScene(user)
		completeDestroy(user)
	end,
}

part.enter["enter_350042600"] = function(user: User, _field: Field)
	if user:questState(Q.destroy) ~= 2 then
		completeDestroy(user)
	end
	common.talk(user)
	core.me(user, "A flare launcher! If the Alliance sees the signal, they'll know the deck is open.")
	common.endScene(user)
	if not common.retryInput(user, 7, "The flare misfired. Try again?") then
		user:message("Talk to Epic in the Conference Room when you want to try again.")
		core.go(user, core.hub)
		return
	end
	common.sound(user, "flare_fire")
	core.go(user, F.signalFlare)
end

part.enter["enter_350042601"] = function(user: User, _field: Field)
	direction.begin(user)
	user:setVanish(true)
	common.sound(user, "flare_ball")
	user:delay(flareMs)
	common.sound(user, "flare_appear")
	user:monologue("\r\n\r\nA red star climbs into the sky above the Black Heaven.")
	user:monologue("\r\nSomewhere out there, the Alliance is watching.", true)
	user:delay(500)
	user:setVanish(false)
	core.go(user, F.afterFlare)
end

part.enter["enter_350042602"] = function(user: User, _field: Field)
	user:dismountVehicle()
	direction.begin(user)
	core.spawnNpc(user, N.pulverizer, 2300, deckFloorY)
	common.npcAction(user, N.pulverizer, "appear")
	common.sound(user, "crusherMove")
	user:tremble(true, 0, 3)
	user:delay(pulverizerAppearMs)
	direction.finish(user)
	common.talk(user)
	core.me(user, "That's... the Pulverizer! It followed me all the way from Verne Mine?!")
	core.me(user, "It's heading straight for the Demolishizer! Get out, get out, get out!")
	common.endScene(user)
	direction.begin(user)
	common.sound(user, "explosion3")
	user:tremble(true, 0, 5)
	user:delay(1200)
	core.go(user, F.wreck)
end

part.enter["enter_350042603"] = function(user: User, _field: Field)
	user:dismountVehicle()
	if user:questState(S.unstoppable) ~= 2 then
		common.talk(user)
		core.me(user, "It tore the Demolishizer apart like paper... and it's coming for me next.")
		core.me(user, "The flare is up. I just have to stay alive until help arrives. Run!")
		common.endScene(user)
		core.finishStep(user, S.unstoppable, U.unstoppable)
		core.step(user, S.cleared, false)
	end
	common.chain(user, "chase")
end

part.enter["enter_350042720"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	if core.flagOf(state, "chaseDone") then
		core.go(user, F.deadEnd)
		return
	end
	if core.flagOf(state, "chaseFailed") then
		common.talk(user)
		core.me(user, "I'm still in one piece. Barely. Here it comes again!")
		common.endScene(user)
		user:message("Take the path to the left and outrun the Pulverizer for 90 seconds.")
		return
	end
	if not common.seen(user, K.chase) then
		common.talk(user)
		core.me(user, "Its treads are shaking the whole deck. I can't fight that thing.")
		core.me(user, "Ninety seconds. If I can keep ahead of it for ninety seconds, the Alliance will be here.")
		common.endScene(user)
		common.markSeen(user, K.chase)
	end
	user:message("Take the path to the left and outrun the Pulverizer for 90 seconds.")
end

part.portal["enter_BHrunning"] = function(user: User, portal: Portal)
	local state = common.state(user)
	if user.fieldId ~= F.chaseHub or state == nil then
		portal:refuse()
		return
	end
	if core.flagOf(state, "chaseDone") then
		core.go(user, F.deadEnd)
		return
	end
	core.go(user, F.chase)
end

part.enter["enter_350042700"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil or core.flagOf(state, "chaseDone") then
		return
	end
	user:showClock(common.remaining(state, "chaseDeadline", chaseSeconds))
	user:balloonMessage("Run! Don't let the Pulverizer catch you!", 3)
end

part.enter["enter_350043000"] = function(user: User, _field: Field)
	direction.begin(user)
	common.sound(user, "crusherStay")
	user:tremble(false, 0, 3)
	user:delay(1000)
	direction.finish(user)
	common.talk(user)
	core.me(user, "A dead end! There's nowhere left to run...")
	core.say(user, N.claudine, 2, "Get DOWN!")
	common.endScene(user)
	direction.begin(user)
	common.sound(user, "explosion5")
	user:delay(1000)
	core.go(user, F.aboveDeck)
end

part.enter["enter_350043001"] = function(user: User, _field: Field)
	core.spawnNpc(user, N.claudineActor, 760, aboveDeckY)
	core.spawnNpc(user, N.belle, 940, aboveDeckY)
	core.spawnNpc(user, N.brighton, 1040, aboveDeckY)
	core.spawnNpc(user, N.checky, 1140, aboveDeckY)
	core.spawnNpc(user, N.irvin, 1260, aboveDeckY)
	common.npcAction(user, N.claudineActor, "shoot")
	common.talk(user)
	core.say(user, N.claudine, 3, "I've watched that machine grind down too many of my friends. I'm not letting it have you too.")
	common.npcAction(user, N.belle, "shoot")
	core.say(user, N.belle, 0, "Did somebody order an air strike?")
	core.say(user, N.checky, 0, "Cannons down! Ha! I told you we weren't dead!")
	core.say(user, N.brighton, 0, "Our airships went down, but a pilot pulled us out of the sky before we hit the ground.")
	core.portrait(user, N.irvin, "Name's Irvin. I know Gelimer... better than I'd like to.")
	core.say(user, N.claudine, 1, "...I was hard on you before. I was wrong. You opened this deck for the whole Alliance.")
	core.me(user, "Then let's finish what we started.")
	common.endScene(user)
	common.chain(user, "edelstein")
end

part.enter["enter_350044000"] = function(user: User, _field: Field)
	if common.seen(user, K.edelstein) then
		user:message("Slip through the Secret Path. Stay out of the guards' sight.")
		return
	end
	direction.begin(user)
	user:setVanish(true)
	user:delay(500)
	user:monologue("\r\n\r\nMeanwhile, far below Edelstein...")
	user:monologue("\r\nA certain puppeteer has business with the Resistance. For a little while, you walk in his shoes.", true)
	user:delay(500)
	user:setVanish(false)
	direction.finish(user)
	common.talk(user)
	core.say(user, N.francis, 0, "The Resistance hides its precious prisoner down here. How rude of them not to invite me.")
	core.say(user, N.francis, 3, "Guards on every path. Well then. A true artist never takes the front door.")
	common.endScene(user)
	common.markSeen(user, K.edelstein)
	user:message("Slip through the Secret Path. Stay out of the guards' sight.")
end

part.portal["col_350044000"] = function(user: User, _portal: Portal)
	user:message("Francis: A secret entrance with no lock. Truly, the Resistance trusts the world too much.")
end

part.enter["enter_350044001"] = function(user: User, _field: Field)
	user:message("Reach the hospital room at the far end. If a guard spots you, you'll be sent back to the start.")
end

part.portal["col_350044001"] = function(user: User, _portal: Portal)
	user:message("Francis: If anyone asks, I am a very handsome crate.")
end

part.enter["enter_350044002"] = function(user: User, _field: Field)
	if user:questState(S.cleared) == 2 then
		return
	end
	core.spawnNpc(user, N.orchid, 620, hospitalFloorY)
	common.npcAction(user, N.orchid, "ill")
	common.talk(user)
	core.say(user, N.francis, 1, "Wakey, wakey, Commander. Your loyal puppeteer has come to rescue you.")
	core.say(user, N.orchid, 3, "...Lotus? Lotus, is that you?")
	core.say(user, N.francis, 2, "It's Francis. The handsome one. Do try to keep up.")
	common.npcAction(user, N.orchid, "stand")
	core.say(user, N.orchid, 0, "Francis. Then listen to me. Gelimer used us. He used her. Gather everyone who is still loyal.")
	core.say(user, N.orchid, 1, "When Gelimer falls, the Black Wings will answer to us again. And I will bring Lotus home.")
	core.say(user, N.francis, 0, "As you command. Though a little gratitude never hurt a rescue.")
	common.endScene(user)
	core.go(user, F.heavenView)
end

part.enter["enter_350044010"] = function(user: User, _field: Field)
	if user:questState(core.actQuest(common.number)) == 2 then
		core.go(user, core.hub)
		return
	end
	direction.begin(user)
	core.screen(user, "gal")
	user:delay(2000)
	direction.finish(user)
	common.talk(user)
	core.say(user, N.gelimer, 0, "The Alliance has taken the deck. Splendid. Every piece is moving exactly as I calculated.")
	core.say(user, N.gelimer, 1, "Come, then, Maple Alliance. Come and see. #rBlack Heaven is ready.#k")
	common.endScene(user)
	core.finishStep(user, S.cleared, U.cleared)
	core.finishAct(user, common.number, S.cleared)
	core.go(user, core.hub)
end

local function obstacleTimerName(fieldId: number): string
	return `{obstacleTimerPrefix}{fieldId}`
end

local function instanceObstaclesLeft(instance: Instance, fieldId: number): number
	local left = 0
	for _, mobId in common.deckObstacles do
		left += instance:mobCount(fieldId, mobId)
	end
	return left
end

local function armObstacleFallback(instance: Instance, fieldId: number)
	if ridingDecks[fieldId] and instanceObstaclesLeft(instance, fieldId) > 0 then
		instance:setTimer(obstacleTimerName(fieldId), obstacleFallbackSeconds)
	end
end

local function collapseObstacles(instance: Instance, fieldId: number)
	local field = instance:field(fieldId)
	if field == nil then
		return
	end
	local removed = 0
	for _, mobId in common.deckObstacles do
		removed += field:removeMobs(mobId)
	end
	if removed > 0 then
		common.tell(instance, fieldId, "The battered obstacles give way and collapse. The path ahead is open!")
	end
end

local function onObstacleTimer(instance: Instance, name: string): boolean
	for fieldId in ridingDecks do
		if name == obstacleTimerName(fieldId) then
			collapseObstacles(instance, fieldId)
			return true
		end
	end
	return false
end

part.hooks.deck = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		armObstacleFallback(instance, fieldId)
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, _killerId: number, _mobId: number)
		if table.find(common.deckObstacles, templateId) ~= nil then
			armObstacleFallback(instance, fieldId)
			return
		end
		local state = instance.state
		if templateId ~= M.demolishizer or fieldId ~= F.deck7 or state.demolished == true then
			return
		end
		state.demolished = true
		local field = instance:field(F.deck7)
		if field ~= nil and field:findNpc(N.demolishizerBody) == 0 then
			field:spawnNpc(N.demolishizerBody, demolishizerSpot.x, demolishizerSpot.y)
		end
		common.tell(instance, F.deck7, "The Demolishizer crashes down, its hatch hanging open. Talk to its body to climb aboard!")
		instance:setTimer(boardTimer, boardSeconds)
	end,
	onTimer = function(instance: Instance, name: string)
		if onObstacleTimer(instance, name) then
			return
		end
		local state = instance.state
		if name ~= boardTimer or state.boarded == true then
			return
		end
		state.boarded = true
		common.tell(instance, F.deck7, "You haul yourself into the Demolishizer's cockpit.")
		common.warpLiving(instance, F.deck7, F.deck8)
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, _a: any, _b: any, _c: any, _d: any)
		if name == "boarded" then
			instance.state.boarded = true
			instance:cancelTimer(boardTimer)
		end
	end,
}

part.hooks.chase = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.chase and state.chaseRunning ~= true and state.chaseDone ~= true then
			state.chaseRunning = true
			state.chaseFailed = false
			state.chaseDeadline = os.time() + chaseSeconds
			instance:setTimer(chaseTimer, chaseSeconds)
		elseif fieldId == F.chaseHub and state.chaseRunning == true then
			state.chaseRunning = false
			state.chaseFailed = true
			state.chaseDeadline = nil
			instance:cancelTimer(chaseTimer)
			instance:message(user.id, "The Pulverizer caught you. Take the path again when you're ready.")
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if name ~= chaseTimer or state.chaseRunning ~= true then
			return
		end
		state.chaseRunning = false
		state.chaseDone = true
		state.chaseDeadline = nil
		common.warpLiving(instance, F.chase, F.deadEnd)
	end,
}

part.hooks.edelstein = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId == F.secretPath then
			common.spawnOnce(instance, F.secretPath, M.guard, guardSpots)
		end
	end,
	onBanMap = function(instance: Instance, characterId: number, mobTemplateId: number, fieldId: number): boolean
		if mobTemplateId ~= M.guard or fieldId ~= F.secretPath then
			return false
		end
		if common.freshBan(instance, characterId) then
			instance:message(characterId, "Francis: Spotted! A strategic retreat, then. Back to the entrance.")
			instance:warp(characterId, F.secretPath, secretPathStart)
		end
		return true
	end,
}

return part
