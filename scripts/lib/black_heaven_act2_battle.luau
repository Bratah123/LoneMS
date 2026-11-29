--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act2_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local K = common.scene
local M = common.mob
local R = common.record

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local altPrompt = 3
local downPrompt = 4
local upPrompt = 7
local balloonSeconds = 3
local killReportEvery = 10
local stillMs = 3500
local raidFloorY = 120
local deckFloorY = -237
local cygnusDeckY = -364

local corridorNext: { [number]: number } = {
	[F.corridor1] = F.corridor2,
	[F.corridor2] = F.corridor3,
	[F.corridor3] = F.raidWaist,
	[F.corridor4] = F.corridor5,
}

local decks = { F.deck1, F.deck2, F.deck3, F.deck4, F.deck5, F.deck6 }
local deckGoal: { [number]: number } = { [1] = 50, [2] = 60, [3] = 70, [5] = 100 }
local bossDeck = 4
local carrierDeck = 6
local hordeDeck = 5
local uncounted: { [number]: boolean } = {
	[M.bomberA] = true,
	[M.bomberB] = true,
	[M.carrier] = true,
	[M.carrierScenery] = true,
	[M.missile] = true,
}
local bossRecordRank: { [string]: number } = {
	[""] = 0,
	[R.stage4] = 1,
	[R.stage5] = 2,
	[R.stage6] = 3,
}

local function deckIndex(fieldId: number): number?
	return table.find(decks, fieldId)
end

local function plain(user: User, npcId: number, text: string)
	core.plain(user, npcId, text)
end

local function deckFlag(index: number): string
	return `deck{index}`
end

local function killKey(index: number): string
	return `kills{index}`
end

local function deckCleared(user: User, index: number): boolean
	if index <= bossDeck and common.questDone(user, S.shapeshifter) then
		return true
	end
	if index == bossDeck and common.questDone(user, Q.stage4) then
		return true
	end
	if index == hordeDeck and common.questDone(user, Q.stage5) then
		return true
	end
	if index == carrierDeck and common.questDone(user, Q.stage6) then
		return true
	end
	return core.flagOf(common.state(user), deckFlag(index))
end

local function nextDeck(user: User): number
	for index = 1, #decks do
		if not deckCleared(user, index) then
			return index
		end
	end
	return #decks
end

local function deckObjective(user: User, index: number): string
	if index == bossDeck then
		return "Defeat the Flying Master of Disguise."
	elseif index == carrierDeck then
		return "Destroy the Black Wing Carrier!"
	end
	local goal = deckGoal[index] or 0
	local kills = math.min(core.numberOf(common.state(user), killKey(index)), goal)
	return `Defeat {goal} Black Wing androids ({kills}/{goal}).`
end

part.enter["enter_350022010"] = function(user: User, _field: Field)
	if common.questDone(user, S.intruders) then
		common.nextAfterGap(user, "battle")
		return
	end
	if not common.seen(user, K.raidBriefing) then
		common.spawn(user, N.neinheart, 250, raidFloorY)
		common.talk(user)
		core.say(user, N.neinheart, 0, "Black Wing androids are swarming the corridors below. The crew can't hold them alone.")
		core.say(user, N.neinheart, 1, "Clear the corridors and drive them back toward the waist deck. I'll rally the Knights topside.")
		common.done(user)
		common.markSeen(user, K.raidBriefing)
	end
	user:message("Clear the corridors. The way in is the door on the left.")
end

part.portal["pt_inship"] = function(user: User, _portal: Portal)
	core.go(user, F.corridor1)
end

local function corridorHint(user: User)
	local left = user.field:mobCount()
	if left > 0 then
		user:message(`Clear the corridor: {left} enemies left.`)
	else
		user:message("This corridor is clear. Push on through the far door.")
	end
end

part.enter["enter_inship1"] = function(user: User, _field: Field)
	user:balloonMessage("Cygnus Soldier: They came out of the fog! Help us!", balloonSeconds)
	corridorHint(user)
end

part.enter["enter_inship2"] = function(user: User, _field: Field)
	corridorHint(user)
end

part.enter["enter_inship3"] = function(user: User, _field: Field)
	corridorHint(user)
end

part.enter["enter_inship4"] = function(user: User, _field: Field)
	if user.field:mobCount(M.eleanor) > 0 then
		user:message("Eleanor the Black Witch blocks the corridor. Careful: she turns damage back on her attackers.")
	end
	corridorHint(user)
end

part.enter["enter_inship5"] = function(user: User, _field: Field)
	user:balloonMessage("Resistance Soldier: Almost there! The deck is just ahead!", balloonSeconds)
	corridorHint(user)
end

part.portal["inship_next"] = function(user: User, portal: Portal)
	local left = user.field:mobCount()
	if left > 0 then
		user:message(`{left} enemies are still standing. Clear the corridor first.`)
		portal:refuse()
		return
	end
	local nextField = corridorNext[user.fieldId]
	if nextField ~= nil then
		core.go(user, nextField)
		return
	end
	if user.fieldId ~= F.corridor5 then
		portal:refuse()
		return
	end
	common.talk(user)
	core.say(user, N.neinheart, 0, "The corridors are ours again. Well fought.")
	core.say(user, N.neinheart, 1, "But the androids are still pouring onto the main deck. Topside, now!")
	common.done(user)
	common.finishStep(user, S.intruders, U.intruders)
	common.next(user, "battle")
end

part.portal["inship_out"] = function(user: User, _portal: Portal)
	core.go(user, F.raidStorage, "out00")
end

part.portal["bhnone"] = function(_user: User, _portal: Portal) end

part.enter["enter_350022400"] = function(user: User, _field: Field)
	if not common.seen(user, K.raidWaist) then
		common.talk(user)
		plain(user, N.cygnusSoldier, "The waist deck held, but most of the boarding party went forward!")
		core.me(user, "(The forward corridors, then. Through the center door.)")
		common.done(user)
		common.markSeen(user, K.raidWaist)
	end
	user:message("The forward corridors are through the center door.")
end

part.portal["350022400_center"] = function(user: User, _portal: Portal)
	core.go(user, F.corridor4)
end

part.enter["enter_350023000"] = function(user: User, _field: Field)
	if common.questDone(user, Q.stage6) then
		core.go(user, F.aboveDeck)
		return
	end
	if not common.seen(user, K.battleBriefing) then
		common.talk(user)
		core.say(user, N.neinheart, 0, "Androids are dropping onto the decks from those carriers! Gupi, Dolpi and Lepi are holding the bow.")
		core.say(user, N.athena, 0, "We'll keep the Empress safe here. Clear the ship decks one by one, starting from the east.")
		core.say(user, N.cygnus, 1, `Please be careful, #b{user.name}#k.`)
		common.done(user)
		common.markSeen(user, K.battleBriefing)
	end
	local index = nextDeck(user)
	user:message(`Ship Deck {index} is through the door on the east side. {deckObjective(user, index)}`)
end

local siblingCalls: { [string]: string } = {
	gupi = "Gupi: Rah! Coming through!",
	gupi2 = "Dolpi: Watch the sky! More of them are dropping in!",
	gupi3 = "Lepi: Sorry, androids! Nothing personal!",
	gupi4 = "Gupi: We've got your back. Go, go!",
	gupi5 = "Dolpi: Aim for the ones with the bombs first!",
}

part.portal["350023000_col"] = function(user: User, portal: Portal)
	local call = siblingCalls[portal.name]
	if call ~= nil then
		user:balloonMessage(call, balloonSeconds)
	end
end


part.portal["350023000_west"] = function(user: User, portal: Portal)
	user:message("The fight is out on the ship decks to the east.")
	portal:refuse()
end

local function stage4(user: User)
	if common.questDone(user, Q.stage4) then
		return
	end
	common.talk(user)
	core.say(user, N.dolpi, 1, "Something huge is coming out of the fog... a Black Wing carrier! It's opening fire!")
	core.say(user, N.gupi, 1, "Dodge it! Press #bAlt#k when the marker hits the zone!")
	common.done(user)
	local dodged = core.input(user, altPrompt)
	common.finishDummy(user, Q.stage4)
	common.talk(user)
	if dodged then
		core.say(user, N.lepi, 0, "Whew! That was close. Sorry for screaming.")
	else
		core.say(user, N.lepi, 1, "Ow, ow... it grazed us. We're okay! Mostly!")
	end
	core.say(user, N.dolpi, 0, "That flying thing we just beat... it was Baroq again, wasn't it? He slipped away into the fog.")
	common.done(user)
	common.finishStep(user, S.shapeshifter, U.shapeshifter)
	common.startQuest(user, S.carrier)
	user:message("Push on east to Ship Deck 5.")
end

local function stage5(user: User)
	if common.questDone(user, Q.stage5) then
		return
	end
	common.talk(user)
	core.say(user, N.lepi, 1, "The carrier's charging its main cannon... it's aiming right at us!")
	core.say(user, N.dolpi, 1, "Get down! Press #bDown#k when the marker is in the zone!")
	common.done(user)
	core.input(user, downPrompt)
	common.finishDummy(user, Q.stage5)
	common.talk(user)
	core.say(user, N.gupi, 0, "Missed us! Now it's pulling alongside Ship Deck 6. Let's bring that thing down! Rah!")
	common.done(user)
	user:message("The Black Wing Carrier is alongside Ship Deck 6. Destroy it!")
end

local function inBattle(user: User): boolean
	return user.instanceId ~= 0 and (user.fieldId == F.battleDeck or deckIndex(user.fieldId) ~= nil)
end

local function settleStages(user: User)
	if deckCleared(user, bossDeck) then
		stage4(user)
	end
	if deckCleared(user, hordeDeck) then
		stage5(user)
	end
end

local function carrierDown(user: User)
	settleStages(user)
	if not common.questDone(user, Q.stage6) then
		common.talk(user)
		core.say(user, N.gupi, 1, "It's going down! The whole carrier is coming apart!")
		core.say(user, N.lepi, 1, "Jump clear before it drags the deck down with it! Press #bUp#k when the marker is in the zone!")
		common.done(user)
		core.input(user, upPrompt)
		common.finishDummy(user, Q.stage6)
	end
	common.startQuest(user, S.carrier)
	common.finishStep(user, S.carrier, U.carrier)
	if inBattle(user) then
		core.go(user, F.aboveDeck)
	end
end

part.quest[Q.stage4] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		stage4(user)
	end,
}

part.quest[Q.stage5] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		stage5(user)
	end,
}

part.quest[Q.stage6] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		carrierDown(user)
	end,
}

part.portal["board1_west"] = function(user: User, portal: Portal)
	local index = deckIndex(user.fieldId)
	if index == nil then
		portal:refuse()
		return
	end
	if index == carrierDeck and deckCleared(user, carrierDeck) then
		carrierDown(user)
		return
	end
	core.go(user, F.battleDeck, "east00")
end

part.portal["350023000_east"] = function(user: User, _portal: Portal)
	settleStages(user)
	core.go(user, decks[nextDeck(user)], "west00")
end

local function boardEast(index: number): (User, Portal) -> ()
	return function(user: User, portal: Portal)
		if deckIndex(user.fieldId) ~= index then
			portal:refuse()
			return
		end
		if not deckCleared(user, index) then
			user:message(deckObjective(user, index))
			portal:refuse()
			return
		end
		settleStages(user)
		core.go(user, decks[index + 1], "west00")
	end
end

for index = 1, #decks - 1 do
	part.portal[`board{index}_east`] = boardEast(index)
end

part.enter["CGboard_enter"] = function(user: User, _field: Field)
	local index = deckIndex(user.fieldId)
	if index == nil then
		return
	end
	if index == carrierDeck then
		if deckCleared(user, carrierDeck) then
			carrierDown(user)
			return
		end
		core.voice(user, "carrier/1")
		user:balloonMessage("Gupi: That's the carrier! Hiver must be aboard!", balloonSeconds)
	elseif index == bossDeck and not deckCleared(user, bossDeck) then
		user:balloonMessage("Dolpi: Look out, something's flying in fast!", balloonSeconds)
	end
	if deckCleared(user, index) then
		user:message(`Ship Deck {index} is clear. Move on through the door on the east side.`)
		return
	end
	user:message(deckObjective(user, index))
end

local function advanceBossRecord(instance: Instance, characterId: number, value: string)
	local current = instance:questEx(characterId, Q.bossRecord, R.boss)
	if (bossRecordRank[current] or 0) >= (bossRecordRank[value] or 0) then
		return
	end
	instance:setQuestEx(characterId, Q.bossRecord, R.boss, value)
end

local function clearDeck(instance: Instance, index: number, fieldId: number, characterId: number)
	instance.state[deckFlag(index)] = true
	if index == carrierDeck then
		common.tell(instance, fieldId, "The Black Wing Carrier is breaking apart! Click the light bulb, or run for the west door to jump clear.")
		advanceBossRecord(instance, characterId, R.stage6)
		return
	end
	common.tell(instance, fieldId, `Ship Deck {index} is clear! Move on through the door on the east side.`)
	if index == bossDeck then
		advanceBossRecord(instance, characterId, R.stage4)
	elseif index == hordeDeck then
		advanceBossRecord(instance, characterId, R.stage5)
	end
end

part.hooks.battle = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId ~= F.battleDeck then
			return
		end
		local state = instance.state
		for index = 1, #decks do
			if state[deckFlag(index)] ~= true then
				state[killKey(index)] = 0
			end
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, _mobId: number)
		local index = deckIndex(fieldId)
		local state = instance.state
		if index == nil or state[deckFlag(index)] == true then
			return
		end
		local player = common.credited(instance, killerId, fieldId)
		if index == bossDeck then
			if templateId == M.flyingDisguise then
				clearDeck(instance, index, fieldId, player)
			end
			return
		end
		if index == carrierDeck then
			if templateId == M.carrier then
				clearDeck(instance, index, fieldId, player)
			end
			return
		end
		if uncounted[templateId] then
			return
		end
		local goal = deckGoal[index]
		if goal == nil then
			return
		end
		local kills = core.numberOf(state, killKey(index)) + 1
		state[killKey(index)] = kills
		if kills >= goal then
			clearDeck(instance, index, fieldId, player)
		elseif kills % killReportEvery == 0 and player ~= 0 then
			instance:message(player, `Androids defeated: {kills}/{goal}`)
		end
	end,
}

local function aboveDeckCast(user: User)
	common.spawn(user, N.cygnus, -2148, cygnusDeckY)
	common.spawn(user, N.athena, -1921, deckFloorY)
	common.spawn(user, N.neinheart, -2027, deckFloorY, true)
	common.spawn(user, N.gupi, -1700, deckFloorY)
	common.spawn(user, N.dolpi, -1630, deckFloorY)
	common.spawn(user, N.lepi, -1560, deckFloorY)
end

part.enter["enter_350024000"] = function(user: User, _field: Field)
	if common.seen(user, K.victory) then
		core.go(user, F.inFog)
		return
	end
	aboveDeckCast(user)
	common.talk(user)
	core.say(user, N.gupi, 1, "Rah! We did it! That carrier is going down in flames!")
	core.say(user, N.athena, 1, "The Black Wings won't trouble this fleet again any time soon.")
	core.say(user, N.cygnus, 1, "Everyone... thank you. Truly.")
	core.say(user, N.neinheart, 0, "Save the celebrating. Something is wrong with this fog. It's getting thicker, not thinner.")
	common.done(user)
	common.markSeen(user, K.victory)
	core.go(user, F.inFog)
end

part.enter["enter_350024001"] = function(user: User, _field: Field)
	if common.seen(user, K.fog) then
		core.go(user, F.revealed)
		return
	end
	common.lock(user)
	user:delay(1000)
	user:tremble(true, 0, 2)
	user:monologue("\r\n\r\nThe fog closed in until the bow of the Lumiere vanished from sight.")
	user:monologue("\r\nThen something vast began to move inside it.", true)
	common.markSeen(user, K.fog)
	core.go(user, F.revealed)
end

part.enter["enter_350024010"] = function(user: User, _field: Field)
	if common.seen(user, K.reveal) then
		common.nextAfterGap(user, "fog")
		return
	end
	common.lock(user)
	user:delay(1000)
	core.still(user, "BH_pic1", stillMs)
	user:delay(stillMs)
	core.still(user, "BH_pic2", stillMs)
	user:delay(stillMs)
	core.still(user, "BH_pic3", stillMs)
	user:delay(stillMs)
	user:monologue("\r\n\r\nA fortress the size of a city hung in the sky.")
	user:monologue("\r\nThe carrier had been nothing but its herald. This was #rBlack Heaven#k.", true)
	common.markSeen(user, K.reveal)
	common.next(user, "fog")
end

return part
