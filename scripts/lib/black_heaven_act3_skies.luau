--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act3_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local K = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: { [string]: any } },
}

local airBattleServed = true

local partsNeeded = 30
local cornerFloorY = -118
local deckFloorY = -237
local flightFloorY = 95
local airFailureKind = "air"
local airModeFight = "fight"
local airModeSkip = "skip"
local shooterHearts = 3
local shooterMaxHearts = 5
local bossStage = 4
local batteryKinds = 3
local killsPerCharge = 3
local firstWaveDelaySeconds = 3
local nextWaveDelaySeconds = 2
local nextStageDelaySeconds = 3
local airTickSeconds = 2
local airWaveTimer = "airWave"
local airTickTimer = "airTick"
local airStageTimer = "airStage"
local airLimitTimer = "airLimit"
local airOutTimer = "airOut"
local airOutSeconds = 3
local airLimitSeconds = 15 * 60
local carrierFallMs = 3000
local modeWaitMs = 600

type Collection = {
	quest: number,
	item: number,
	deck: number,
	step: number,
	units: number,
	nextStep: number?,
	nextQuest: number?,
	ask: string,
	thanks: string,
	where: string,
}

local collections: { Collection } = {
	{
		quest = Q.steel,
		item = common.item.steel,
		deck = F.aboveDeckOne,
		step = S.mechanic,
		units = U.mechanic,
		nextStep = S.why,
		nextQuest = Q.bolts,
		ask = "First thing's first: the hulls are full of holes. Bring me #b30 Dented Steel Plates#k. The Black Wings on the first stretch of deck carry them.",
		thanks = "Steel plates! Dented, but they'll do. Hold still, airship, this won't hurt a bit... Bang, bang, bang!",
		where = "Collect Dented Steel Plates on the first stretch of Above Deck (east).",
	},
	{
		quest = Q.bolts,
		item = common.item.bolts,
		deck = F.aboveDeckTwo,
		step = S.why,
		units = U.why,
		nextStep = S.hope,
		nextQuest = Q.fuel,
		ask = "Hull's patched, but the engines are rattling loose. I need #b30 Junky Bolts#k. Try the middle stretch of deck.",
		thanks = "Bolts, glorious bolts! Twist, twist, tighten... Listen to that engine purr!",
		where = "Collect Junky Bolts on the middle stretch of Above Deck (east).",
	},
	{
		quest = Q.fuel,
		item = common.item.fuel,
		deck = F.aboveDeckThree,
		step = S.hope,
		units = 0,
		nextStep = nil,
		nextQuest = nil,
		ask = "Last piece: a ship's no good without something to burn. Bring me #b30 High-Efficiency Fuel#k from the far end of the deck.",
		thanks = "That's the good stuff! Tanks full, engines warm. The airships are ready to fly!",
		where = "Collect High-Efficiency Fuel on the far stretch of Above Deck (east).",
	},
}

local function collectionOf(questId: number): Collection
	for _, collection in collections do
		if collection.quest == questId then
			return collection
		end
	end
	error(`black heaven act 3 has no collection quest {questId}`)
end

local function activeCollection(user: User): Collection?
	for _, collection in collections do
		if user:questState(collection.quest) == 1 then
			return collection
		end
	end
	return nil
end

local function shipsRepaired(user: User): boolean
	return user:questState(Q.fuel) == 2
end

local function spawnHangarCrew(user: User)
	core.spawnNpc(user, N.checky, 20, cornerFloorY)
	core.spawnNpc(user, N.brighton, -650, cornerFloorY)
	core.spawnNpc(user, N.belle, -720, cornerFloorY)
end

local function showBrokenShips(user: User)
	if shipsRepaired(user) then
		return
	end
	local broken = user:quest(Q.brokenShips)
	if broken.state == 0 then
		broken:forceStart()
	end
end

local function showRepairedShips(user: User)
	local broken = user:quest(Q.brokenShips)
	if broken.state == 1 then
		broken:completeWithoutAct()
	end
	local fixed = user:quest(Q.fixedShips)
	if fixed.state == 0 then
		fixed:forceStart()
	end
end

local function offerCollection(user: User, collection: Collection): boolean
	local quest = user:quest(collection.quest)
	if quest.state ~= 0 then
		return quest.state == 1
	end
	local accepted = core.ask(user, N.checky, 0, collection.ask)
	if not accepted then
		core.say(user, N.checky, 0, "No rush. Well, a little rush. Talk to me when you're ready.")
		return false
	end
	quest:forceStart()
	core.step(user, collection.step, false)
	return true
end

local function handIn(user: User, collection: Collection): boolean
	local quest = user:quest(collection.quest)
	if quest.state ~= 1 or user:itemCount(collection.item) < partsNeeded then
		return false
	end
	if not user:removeItem(collection.item, partsNeeded) then
		return false
	end
	quest:forceComplete()
	if collection.units > 0 then
		core.finishStep(user, collection.step, collection.units)
	end
	if collection.nextStep ~= nil then
		core.step(user, collection.nextStep, false)
	end
	if collection.nextQuest == nil then
		showRepairedShips(user)
	end
	core.say(user, N.checky, 0, collection.thanks)
	if collection.nextQuest ~= nil then
		offerCollection(user, collectionOf(collection.nextQuest))
	else
		core.say(user, N.checky, 0, "Climb up to the launch platform above us when you're ready. I'll be in the lead airship!")
	end
	return true
end

local function settleCollectionSteps(user: User)
	for _, collection in collections do
		if user:questState(collection.quest) == 2 then
			if collection.units > 0 then
				core.finishStep(user, collection.step, collection.units)
			end
			if collection.nextStep ~= nil then
				core.step(user, collection.nextStep, false)
			end
		end
	end
end

local function nextCollectionToOffer(user: User): Collection?
	if shipsRepaired(user) or activeCollection(user) ~= nil then
		return nil
	end
	for _, collection in collections do
		if user:questState(collection.quest) == 0 then
			return collection
		end
	end
	return nil
end

local function hintFor(user: User)
	if shipsRepaired(user) then
		if user:questState(S.hope) == 2 then
			user:message("Climb to the launch platform to fly back toward Black Heaven.")
		else
			user:message("The airships are ready. Climb to the launch platform above.")
		end
		return
	end
	local collection = activeCollection(user)
	if collection ~= nil then
		user:message(collection.where)
		return
	end
	user:message("Talk to Checky.")
end

part.enter["enter_350032000"] = function(user: User, _field: Field)
	if common.seen(user, K.hangarDeck) then
		core.go(user, F.corner)
		return
	end
	core.spawnNpc(user, N.neinheart, -2150, deckFloorY)
	core.spawnNpc(user, N.cygnus, -2250, deckFloorY)
	core.spawnNpc(user, N.claudine, -1750, deckFloorY, true)
	core.spawnNpc(user, N.checky, -1650, deckFloorY, true)
	common.talk(user)
	core.say(user, N.neinheart, 0, "The Lumiere is flying level again. We strike now, while Black Heaven is still turning toward us.")
	core.say(user, N.neinheart, 1, "The Cygnus Knights hold the Lumiere. Kyrin's pirates will harry the enemy guns. The Resistance flies around the flank and hits the power chamber.")
	core.say(user, N.claudine, 0, "And you're flying with us. We need someone who can cut through whatever's waiting in there.")
	core.say(user, N.checky, 0, "One small problem! The airships in the hangar took a beating in the attack. I can fix them, but I need parts.")
	core.say(user, N.cygnus, 0, "Then help Checky, quickly. Every minute we wait, Gelimer's guns come closer.")
	common.done(user)
	common.markSeen(user, K.hangarDeck)
	core.go(user, F.corner)
end

local function countPendingFailure(user: User): number
	if not common.flagOf(common.state(user), "airFailPending") then
		return core.failures(user, airFailureKind)
	end
	user:signalInstance("airFailCounted")
	return core.addFailure(user, airFailureKind)
end

local afterFailure: (User, number) -> ()

part.enter["enter_350032400"] = function(user: User, _field: Field)
	local airFailed = common.flagOf(common.state(user), "airFailPending")
	local failures = countPendingFailure(user)
	spawnHangarCrew(user)
	showBrokenShips(user)
	if airFailed and user:questState(S.hope) ~= 2 then
		afterFailure(user, failures)
		return
	end
	settleCollectionSteps(user)
	local collection = activeCollection(user)
	local readyToHandIn = collection ~= nil and user:itemCount(collection.item) >= partsNeeded
	local firstVisit = not common.seen(user, K.corner)
	local toOffer = nextCollectionToOffer(user)
	if not readyToHandIn and not firstVisit and toOffer == nil then
		hintFor(user)
		return
	end
	common.talk(user)
	if collection ~= nil and readyToHandIn then
		handIn(user, collection)
	end
	if firstVisit then
		common.markSeen(user, K.corner)
		core.say(user, N.checky, 0, "Welcome to my workshop! Well, it's a corner of the deck. But it's MY corner.")
		core.say(user, N.belle, 0, "Look at them... Half the airships can barely hold together.")
		core.say(user, N.brighton, 0, "Checky can work miracles, but even miracles need nuts and bolts.")
	end
	local offer = nextCollectionToOffer(user)
	if offer ~= nil then
		offerCollection(user, offer)
	end
	common.done(user)
	hintFor(user)
end

local function collectionStart(collection: Collection): (Npc, User, Quest) -> ()
	return function(_npc: Npc, user: User, quest: Quest)
		if quest.state ~= 0 then
			return
		end
		local index = table.find(collections, collection) or 1
		if index > 1 and user:questState(collections[index - 1].quest) ~= 2 then
			return
		end
		common.talk(user)
		offerCollection(user, collection)
		common.done(user)
		hintFor(user)
	end
end

local function collectionEnd(collection: Collection): (Npc, User, Quest) -> ()
	return function(_npc: Npc, user: User, _quest: Quest)
		common.talk(user)
		if not handIn(user, collection) then
			core.say(user, N.checky, 0, `Still short! I need {partsNeeded} of them, not one less.`)
		end
		common.done(user)
		hintFor(user)
	end
end

for _, collection in collections do
	part.quest[collection.quest] = { s = collectionStart(collection), e = collectionEnd(collection) }
end

part.portal["350032400_east"] = function(user: User, portal: Portal)
	local collection = activeCollection(user)
	if collection == nil then
		hintFor(user)
		portal:refuse()
		return
	end
	core.go(user, collection.deck, "west00")
end

part.portal["350032400_west"] = function(user: User, portal: Portal)
	user:message("The way below deck is blocked by the wreckage of the attack.")
	portal:refuse()
end

local function deckEnter(user: User, _field: Field)
	local collection = activeCollection(user)
	if collection == nil or collection.deck ~= user.fieldId then
		user:message("There's nothing more to find here. Head back west to Checky.")
		return
	end
	local have = user:itemCount(collection.item)
	if have >= partsNeeded then
		user:message("You have enough. Head back west to Checky.")
		return
	end
	user:message(`{collection.where} ({have} / {partsNeeded})`)
end

part.enter["enter_350032100"] = deckEnter
part.enter["enter_350032200"] = deckEnter
part.enter["enter_350032300"] = deckEnter

local function finishAirBattle(user: User)
	core.finishStep(user, S.hope, U.hope)
	core.go(user, F.forceField)
end

local function skipLines(user: User)
	core.say(user, N.checky, 0, "New plan! Claudine's squadron is keeping that carrier busy. We fly low, under its guns, and slip right past.")
	core.say(user, N.checky, 0, "Hold on tight. This is going to be bumpy!")
end

local function askToFly(user: User): string?
	local failures = core.failures(user, airFailureKind)
	if not airBattleServed then
		core.say(user, N.checky, 0, "Bad news. The airship's targeting systems won't answer me. We can't win a dogfight like this.")
		if core.ask(user, N.checky, 0, "But we can still fly! Want to sneak past the enemy and head for Black Heaven?") then
			skipLines(user)
			return airModeSkip
		end
		return nil
	end
	if failures >= core.failuresBeforeAirBattleSkip then
		local pick = core.choice(user, N.checky, 0, "That carrier has knocked us out of the sky more than once. How do you want to do this?", {
			"Take off and fight our way through.",
			"Fly low and slip past the carrier.",
			"Not yet.",
		})
		if pick == 0 then
			return airModeFight
		elseif pick == 1 then
			skipLines(user)
			return airModeSkip
		end
		return nil
	end
	if core.ask(user, N.checky, 0, "The lead airship is fueled and ready. Black Wing fighters are waiting out there. Ready to take off?") then
		return airModeFight
	end
	return nil
end

part.portal["350032400_mid"] = function(user: User, portal: Portal)
	if not shipsRepaired(user) then
		hintFor(user)
		portal:refuse()
		return
	end
	if user:questState(S.hope) == 2 then
		core.go(user, F.forceField)
		return
	end
	if common.state(user) == nil then
		portal:refuse()
		return
	end
	common.talk(user)
	local mode = askToFly(user)
	common.done(user)
	if mode == nil then
		portal:refuse()
		return
	end
	user:signalInstance("air", mode)
	core.go(user, F.takeoff)
end

local function airModeOf(user: User): string?
	local state = common.state(user)
	if state == nil then
		return nil
	end
	local mode = state.airMode
	if type(mode) == "string" then
		return mode
	end
	return nil
end

local function takeoffScene(user: User)
	core.spawnNpc(user, N.flyingClaudine, 300, flightFloorY, true)
	core.spawnNpc(user, N.flyingChecky, -150, flightFloorY)
	core.spawnNpc(user, N.flyingBrighton, -260, flightFloorY)
	core.spawnNpc(user, N.flyingBelle, -370, flightFloorY)
	core.spawnNpc(user, N.flyingResistance, 450, flightFloorY, true)
	common.talk(user)
	core.plain(user, N.flyingClaudine, "Here's the plan. My squadron flies straight at that carrier and gives it something to shoot at.")
	core.plain(user, N.flyingClaudine, "While it's busy with us, you four swing around to the flank. Don't stop for anything.")
	core.say(user, N.flyingBelle, 0, "Claudine... be careful.")
	core.plain(user, N.flyingClaudine, "You too. All of you, come back safe. That's an order.")
	common.done(user)
	common.npcAction(user, N.flyingClaudine, "shoot")
end

part.enter["enter_350032401"] = function(user: User, _field: Field)
	local mode = airModeOf(user)
	if mode == nil and common.state(user) ~= nil then
		common.cutscene(user)
		user:delay(modeWaitMs)
		common.done(user)
		mode = airModeOf(user)
	end
	if mode ~= airModeFight and mode ~= airModeSkip then
		core.go(user, F.corner)
		return
	end
	if not common.seen(user, K.takeoff) then
		takeoffScene(user)
		common.markSeen(user, K.takeoff)
	end
	if mode == airModeSkip then
		finishAirBattle(user)
		return
	end
	core.go(user, F.shooter)
end

afterFailure = function(user: User, failures: number)
	common.talk(user)
	local options = { "Try again.", "Not yet." }
	local canSkip = failures >= core.failuresBeforeAirBattleSkip
	if canSkip then
		table.insert(options, 2, "Fly low and slip past the carrier.")
	end
	local pick = core.choice(user, N.checky, 0, "We got shot down! I patched us up, barely. What now?", options)
	if pick == 0 then
		common.done(user)
		user:signalInstance("air", airModeFight)
		core.go(user, F.takeoff)
		return
	end
	if canSkip and pick == 1 then
		skipLines(user)
		common.done(user)
		user:signalInstance("air", airModeSkip)
		finishAirBattle(user)
		return
	end
	core.say(user, N.checky, 0, "Catch your breath, then. Come find me at the platform when you're ready to fly.")
	common.done(user)
end

part.enter["enter_350032500"] = function(user: User, _field: Field)
	if user:questState(S.hope) == 2 then
		core.go(user, F.forceField)
		return
	end
	if not airBattleServed or common.state(user) == nil or airModeOf(user) ~= airModeFight then
		core.go(user, F.corner)
		return
	end
	if not user:shooterBegin({ hearts = shooterHearts, maxHearts = shooterMaxHearts }) then
		log(`[BlackHeaven] act 3 air battle could not start for {user.name}`)
		common.talk(user)
		skipLines(user)
		common.done(user)
		user:signalInstance("air", airModeSkip)
		finishAirBattle(user)
		return
	end
	user:signalInstance("airStart")
end

type Wave = { { id: number, x: number, y: number, hazard: boolean? } }

local airshipLight = 9300941
local airshipMedium = 9300942
local airshipHeavy = 9300943
local gunshipLight = 9300944
local gunshipMedium = 9300945
local gunshipHeavy = 9300946
local guidedLight = 9300947
local guidedHeavy = 9300948
local roundBlades = 9300949
local lowFlame = 9300950
local highFlame = 9300951
local threeWay = 9300952
local carrier = 9300955

local stages: { { Wave } } = {
	{
		{
			{ id = airshipLight, x = 1150, y = -200 },
			{ id = airshipLight, x = 1200, y = -60 },
			{ id = airshipLight, x = 1150, y = 80 },
			{ id = airshipLight, x = 1200, y = 220 },
		},
		{
			{ id = airshipLight, x = 1100, y = -220 },
			{ id = airshipMedium, x = 1200, y = -100 },
			{ id = airshipLight, x = 1100, y = 20 },
			{ id = airshipMedium, x = 1200, y = 140 },
			{ id = airshipLight, x = 1100, y = 260 },
		},
		{
			{ id = airshipMedium, x = 1150, y = -180 },
			{ id = airshipHeavy, x = 1220, y = 40 },
			{ id = airshipMedium, x = 1150, y = 260 },
			{ id = guidedLight, x = 1000, y = 380 },
		},
	},
	{
		{
			{ id = gunshipLight, x = 1150, y = -200 },
			{ id = gunshipLight, x = 1200, y = -40 },
			{ id = gunshipLight, x = 1150, y = 120 },
			{ id = gunshipLight, x = 1200, y = 280 },
		},
		{
			{ id = gunshipMedium, x = 1200, y = -180 },
			{ id = guidedLight, x = 1050, y = -40 },
			{ id = gunshipMedium, x = 1200, y = 80 },
			{ id = guidedLight, x = 1050, y = 220 },
			{ id = gunshipMedium, x = 1200, y = 320 },
			{ id = roundBlades, x = 900, y = 60, hazard = true },
		},
		{
			{ id = gunshipHeavy, x = 1200, y = -120 },
			{ id = threeWay, x = 1100, y = 80 },
			{ id = gunshipHeavy, x = 1200, y = 260 },
			{ id = guidedHeavy, x = 1000, y = 380 },
		},
	},
	{
		{
			{ id = gunshipMedium, x = 1200, y = -200 },
			{ id = guidedHeavy, x = 1050, y = -60 },
			{ id = gunshipMedium, x = 1200, y = 80 },
			{ id = guidedHeavy, x = 1050, y = 220 },
			{ id = gunshipMedium, x = 1200, y = 340 },
			{ id = lowFlame, x = 800, y = 420, hazard = true },
		},
		{
			{ id = threeWay, x = 1150, y = -160 },
			{ id = gunshipHeavy, x = 1220, y = 0 },
			{ id = threeWay, x = 1150, y = 160 },
			{ id = gunshipHeavy, x = 1220, y = 300 },
			{ id = highFlame, x = 700, y = -280, hazard = true },
		},
		{
			{ id = airshipHeavy, x = 1150, y = -220 },
			{ id = gunshipHeavy, x = 1220, y = -80 },
			{ id = guidedHeavy, x = 1050, y = 60 },
			{ id = gunshipHeavy, x = 1220, y = 200 },
			{ id = airshipHeavy, x = 1150, y = 340 },
			{ id = guidedHeavy, x = 1050, y = 400 },
			{ id = roundBlades, x = 850, y = 100, hazard = true },
		},
	},
	{
		{
			{ id = carrier, x = 760, y = 420 },
		},
	},
}

local function stopAir(instance: Instance)
	local state = instance.state
	state.airRunning = false
	state.airWaveLive = false
	instance:cancelTimer(airWaveTimer)
	instance:cancelTimer(airTickTimer)
	instance:cancelTimer(airStageTimer)
	instance:cancelTimer(airLimitTimer)
	instance:removeMobs(F.shooter)
end

local function pilotOf(instance: Instance): number
	return common.numberOf(instance.state, "airPilot")
end

local function leaveAir(instance: Instance, target: number)
	stopAir(instance)
	instance.state.airOutTo = target
	instance:setTimer(airOutTimer, airOutSeconds)
end

local function failAir(instance: Instance)
	instance.state.airFailPending = true
	leaveAir(instance, F.corner)
end

local function winAir(instance: Instance)
	instance.state.airCleared = true
	leaveAir(instance, F.forceField)
end

local function sendPilotOut(instance: Instance)
	local state = instance.state
	local target = common.numberOf(state, "airOutTo")
	state.airOutTo = nil
	local pilot = pilotOf(instance)
	if pilot == 0 or target == 0 then
		return
	end
	instance:shooterEnd(pilot)
	instance:warp(pilot, target)
end

local function rewardStage(instance: Instance, stage: number)
	local pilot = pilotOf(instance)
	if stage < bossStage - 1 then
		instance:shooterLevelUp(pilot)
	elseif stage == bossStage - 1 then
		instance:shooterAddHeart(pilot)
	end
end

local function targetsAlive(instance: Instance, stage: number): number
	local counted: { [number]: boolean } = {}
	local alive = 0
	local waves = stages[stage]
	if waves == nil then
		return 0
	end
	for _, wave in waves do
		for _, entry in wave do
			if entry.hazard ~= true and counted[entry.id] == nil then
				counted[entry.id] = true
				alive += instance:mobCount(F.shooter, entry.id)
			end
		end
	end
	return alive
end

local function isTarget(templateId: number): boolean
	for _, waves in stages do
		for _, wave in waves do
			for _, entry in wave do
				if entry.id == templateId then
					return entry.hazard ~= true
				end
			end
		end
	end
	return false
end

local function spawnWave(instance: Instance)
	local state = instance.state
	local stage = common.numberOf(state, "airStage")
	local index = common.numberOf(state, "airWave") + 1
	local waves = stages[stage]
	if waves == nil or waves[index] == nil then
		return
	end
	local targets = 0
	for _, entry in waves[index] do
		instance:spawnMobs(F.shooter, entry.id, entry.x, entry.y, 1)
		if entry.hazard ~= true then
			targets += 1
		end
	end
	state.airWave = index
	state.airAlive = targets
	state.airWaveLive = true
end

local function waveDone(instance: Instance)
	local state = instance.state
	if state.airWaveLive ~= true then
		return
	end
	state.airWaveLive = false
	local stage = common.numberOf(state, "airStage")
	local waves = stages[stage]
	if waves ~= nil and common.numberOf(state, "airWave") < #waves then
		instance:setTimer(airWaveTimer, nextWaveDelaySeconds)
		return
	end
	instance:removeMobs(F.shooter)
	instance:shooterClear(pilotOf(instance))
	if stage >= bossStage then
		winAir(instance)
		return
	end
	rewardStage(instance, stage)
	instance:setTimer(airStageTimer, nextStageDelaySeconds)
end

local function startAir(instance: Instance, pilot: number)
	local state = instance.state
	stopAir(instance)
	instance:cancelTimer(airOutTimer)
	state.airPilot = pilot
	state.airOutTo = nil
	state.airCleared = false
	state.airFailPending = false
	state.airStage = 1
	state.airWave = 0
	state.airAlive = 0
	state.airKills = 0
	state.airCharges = 0
	if not instance:shooterReady(pilot, 1, false) then
		failAir(instance)
		return
	end
	state.airRunning = true
	instance:setTimer(airWaveTimer, firstWaveDelaySeconds)
	instance:setTimer(airTickTimer, airTickSeconds)
	instance:setTimer(airLimitTimer, airLimitSeconds)
end

local function nextStage(instance: Instance)
	local state = instance.state
	if state.airRunning ~= true then
		return
	end
	local stage = common.numberOf(state, "airStage") + 1
	if stages[stage] == nil then
		return
	end
	state.airStage = stage
	state.airWave = 0
	state.airAlive = 0
	if not instance:shooterReady(pilotOf(instance), stage, stage == bossStage) then
		failAir(instance)
		return
	end
	instance:setTimer(airWaveTimer, firstWaveDelaySeconds)
end

local function onAirKill(instance: Instance, templateId: number, killerId: number)
	local state = instance.state
	if state.airRunning ~= true or not isTarget(templateId) then
		return
	end
	if killerId ~= 0 then
		local kills = common.numberOf(state, "airKills") + 1
		state.airKills = kills
		if kills % killsPerCharge == 0 then
			local charges = common.numberOf(state, "airCharges")
			instance:shooterAddBattery(pilotOf(instance), charges % batteryKinds, 1)
			state.airCharges = charges + 1
		end
	end
	local alive = common.numberOf(state, "airAlive") - 1
	state.airAlive = alive
	if alive <= 0 then
		waveDone(instance)
	end
end

local function onAirTick(instance: Instance)
	local state = instance.state
	if state.airRunning ~= true then
		return
	end
	if state.airWaveLive == true and targetsAlive(instance, common.numberOf(state, "airStage")) == 0 then
		waveDone(instance)
	end
	instance:setTimer(airTickTimer, airTickSeconds)
end

part.hooks.hangar = {
	onSignal = function(instance: Instance, name: string, characterId: number, a: any, _b: any, _c: any, _d: any)
		if name == "air" and (a == airModeFight or a == airModeSkip) then
			instance.state.airMode = a
		elseif name == "airStart" then
			if instance.state.airMode == airModeFight then
				startAir(instance, characterId)
			end
		elseif name == "airFailCounted" then
			instance.state.airFailPending = false
		end
	end,
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId == F.corner then
			instance.state.airMode = nil
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == airWaveTimer then
			if instance.state.airRunning == true then
				spawnWave(instance)
			end
		elseif name == airTickTimer then
			onAirTick(instance)
		elseif name == airStageTimer then
			nextStage(instance)
		elseif name == airLimitTimer then
			if instance.state.airRunning == true then
				instance:shooterFail(pilotOf(instance))
				failAir(instance)
			end
		elseif name == airOutTimer then
			sendPilotOut(instance)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, _mobId: number)
		if fieldId == F.shooter then
			onAirKill(instance, templateId, killerId)
		end
	end,
	onShooter = function(instance: Instance, characterId: number, what: string)
		if instance.state.airRunning ~= true or characterId ~= pilotOf(instance) then
			return
		end
		if what == "fail" then
			failAir(instance)
		elseif what == "exit" then
			leaveAir(instance, F.corner)
		end
	end,
	onLeave = function(instance: Instance, characterId: number, fieldId: number)
		if fieldId ~= F.shooter or characterId ~= pilotOf(instance) then
			return
		end
		if instance.state.airRunning == true then
			stopAir(instance)
		end
		instance:cancelTimer(airOutTimer)
		instance.state.airOutTo = nil
	end,
}

local function flyingCrew(user: User, x: number, y: number)
	core.spawnNpc(user, N.flyingChecky, x, y)
	core.spawnNpc(user, N.flyingBrighton, x - 120, y + 90)
	core.spawnNpc(user, N.flyingBelle, x - 240, y - 90)
end

local function crewAction(user: User, action: string)
	common.npcAction(user, N.flyingChecky, action)
	common.npcAction(user, N.flyingBrighton, action)
	common.npcAction(user, N.flyingBelle, action)
end

local function hideLayer(quest: Quest)
	if quest.state ~= 2 then
		quest:completeWithoutAct()
	end
end

local function showLayer(quest: Quest)
	if quest.state ~= 1 then
		quest:reset()
	end
end

local function carrierDown(user: User)
	if user:questState(S.hope) == 2 or not common.flagOf(common.state(user), "airCleared") then
		return
	end
	core.finishStep(user, S.hope, U.hope)
	common.cutscene(user)
	common.sound(user, "explosion8")
	user:delay(carrierFallMs)
	common.done(user)
	common.talk(user)
	core.say(user, N.checky, 0, "The carrier's going down! Yeehaw! Now, full speed for Black Heaven!")
	common.done(user)
end

part.enter["enter_350033000"] = function(user: User, _field: Field)
	carrierDown(user)
	local barrierLayer = user:quest(Q.shipLayerTwo)
	hideLayer(barrierLayer)
	local fixed = user:quest(Q.fixedShips)
	if fixed.state == 1 then
		fixed:completeWithoutAct()
	end
	flyingCrew(user, -3300, -325)
	common.talk(user)
	core.say(user, N.flyingChecky, 0, "There she is, Black Heaven! And no guns pointed our way. We made it to the flank!")
	core.say(user, N.flyingBelle, 0, "Something's wrong. It's too quiet.")
	core.say(user, N.gelimer, 0, "Did you think I would leave my masterpiece's flank unguarded? How charmingly naive.")
	common.done(user)
	common.cutscene(user)
	showLayer(barrierLayer)
	core.still(user, "barrier", 1800)
	crewAction(user, "barrier")
	user:tremble(true, 0, 3)
	user:delay(1800)
	common.done(user)
	common.talk(user)
	core.say(user, N.flyingBrighton, 0, "A force field! We're stuck in it. I can't move the controls!")
	core.say(user, N.flyingChecky, 0, "He knew. He knew exactly where we'd come from. This was a trap all along!")
	core.say(user, N.flyingChecky, 0, "You're still outside the field. Turn back, now! Warn the others that the plan's been found out!")
	local pick = common.askSelf(user, "Checky, Belle and Brighton are trapped in the barrier.", {
		"I'm not leaving you here!",
		"...Understood. I'll warn the others.",
	})
	if pick == 0 then
		core.say(user, N.flyingBelle, 0, "If you stay, we all go down together. Please. Go!")
	else
		core.say(user, N.flyingChecky, 0, "Good. Don't look back, okay? We'll be fine. Probably.")
	end
	common.done(user)
	common.cutscene(user)
	common.sound(user, "explosion5")
	crewAction(user, "fall")
	user:delay(1500)
	common.done(user)
	core.go(user, F.rescueFlight)
end

part.enter["enter_350033001"] = function(user: User, _field: Field)
	core.spawnNpc(user, N.flyingClaudine, 350, flightFloorY, true)
	common.talk(user)
	core.me(user, "The airships are falling!")
	core.plain(user, N.flyingClaudine, "I see them! Hang on, I'm coming in!")
	common.done(user)
	common.cutscene(user)
	common.npcAction(user, N.flyingClaudine, "shoot")
	common.sound(user, "explosion7")
	user:tremble(true, 0, 3)
	user:delay(1500)
	common.done(user)
	common.talk(user)
	core.plain(user, N.flyingClaudine, "The barrier is throwing me back! I can't reach them!")
	common.done(user)
	core.go(user, F.lastWords)
end

part.enter["enter_350033002"] = function(user: User, _field: Field)
	core.spawnNpc(user, N.flyingBrighton, 120, flightFloorY)
	core.spawnNpc(user, N.flyingBelle, 0, flightFloorY)
	common.talk(user)
	core.say(user, N.flyingBrighton, 1, "Belle... I don't think we're getting out of this one.")
	core.say(user, N.flyingBelle, 1, "Then at least we're going down together. Tell the others... we tried.")
	common.done(user)
	common.cutscene(user)
	common.npcAction(user, N.flyingBelle, "fall2")
	common.npcAction(user, N.flyingBrighton, "fall")
	common.sound(user, "explosion9")
	user:delay(2000)
	common.done(user)
	core.removeNpc(user, N.flyingBelle)
	core.removeNpc(user, N.flyingBrighton)
	common.talk(user)
	core.me(user, "They vanished into the smoke... Belle! Brighton!")
	common.done(user)
	core.go(user, F.coreRoom)
end

part.enter["enter_350033003"] = function(user: User, _field: Field)
	common.talk(user)
	core.say(user, N.gelimer, 0, "Do you hear it? The heartbeat of Black Heaven. The greatest engine Maple World has ever seen.")
	core.say(user, N.gelimer, 1, "And at its heart sleeps the finest power source of all. Isn't that right, Lotus?")
	core.say(user, N.lotus, 0, "...")
	core.say(user, N.gelimer, 0, "The Alliance came to strike my weak point. They will find that I have none.")
	common.done(user)
	core.go(user, F.hoursLater)
end

part.enter["enter_350033004"] = function(user: User, _field: Field)
	common.cutscene(user)
	user:setVanish(true)
	user:delay(800)
	user:monologue("\r\n\r\nFour hours later.")
	user:monologue("\r\nThe Resistance flank detachment has not returned.", true)
	user:setVanish(false)
	common.next(user, "aftermath")
end

return part
