--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act3_common")

local F = common.field
local N = common.npc
local Q = common.quest
local R = common.record
local S = common.step
local U = common.units
local K = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local inputSpace = 0
local inputLeftRight = 1
local inputCtrl = 2
local lyingMs = 20 * 60 * 1000
local quartersFloorY = 58
local hallFloorY = 60
local conferenceFloorY = 120
local mainDeckFloorY = -237
local waistFloorY = 144
local storageFloorY = 120
local pilothouseFloorY = 26
local wheelTurns = 3
local breachGoal = 30
local crowdFirstGoal = 45
local crowdSecondGoal = 60
local bunnyGoal = 5
local breachOpeningWave = 12
local breachMinAlive = 8
local breachRefill = 3
local crowdMinAlive = 20
local crowdRefill = 4
local killNoticeEvery = 5
local recordSet = "1"

local breachSpawnX = { 250, 550, 850, 1150, 1450, 1750, 2050 }
local crowdSpawnX = { 1750, 1950, 2150, 2350, 2550 }
local bunnySpawnX = { -420, -210, 0, 210, 420 }

type Soldier = {
	key: string,
	template: number,
	speaker: number,
	x: number,
	pose: string,
	prompts: { number },
	thanks: string,
}

local hallwaySoldiers: { Soldier } = {
	{
		key = "s1",
		template = N.cygnusSoldier,
		speaker = N.cygnusSoldier,
		x = 164,
		pose = "down",
		prompts = { inputCtrl, inputCtrl, inputLeftRight },
		thanks = "Ugh... my head. Th-thanks. I'll get the others moving!",
	},
	{
		key = "s2",
		template = N.resistanceSoldier,
		speaker = N.resistanceSoldier,
		x = 1140,
		pose = "down",
		prompts = { inputSpace },
		thanks = "Gah! I'm up, I'm up! What hit us?",
	},
}

local bedroomOneSoldiers: { Soldier } = {
	{
		key = "s9",
		template = N.resistanceSoldierThree,
		speaker = N.resistanceSoldier,
		x = -70,
		pose = "down2",
		prompts = { inputCtrl },
		thanks = "I crawled under the bed when the smoke came in... Thank you.",
	},
}

local bedroomTwoSoldiers: { Soldier } = {
	{
		key = "s3",
		template = N.cygnusSoldier,
		speaker = N.cygnusSoldier,
		x = -348,
		pose = "down",
		prompts = { inputCtrl },
		thanks = "Huh? Are we under attack? ...We're under attack!",
	},
	{
		key = "s4",
		template = N.cygnusSoldierTwo,
		speaker = N.cygnusSoldierTwo,
		x = -114,
		pose = "down",
		prompts = { inputSpace },
		thanks = "Enough, enough! I'm awake!",
	},
	{
		key = "s5",
		template = N.cygnusSoldierThree,
		speaker = N.cygnusSoldierTwo,
		x = 187,
		pose = "down",
		prompts = { inputLeftRight },
		thanks = "My armor's scorched... but I can still swing a sword.",
	},
	{
		key = "s6",
		template = N.cygnusSoldierFour,
		speaker = N.cygnusSoldierTwo,
		x = 406,
		pose = "down",
		prompts = { inputSpace },
		thanks = "Five more minutes... Wait, the ship is on fire?!",
	},
}

local bedroomThreeSoldiers: { Soldier } = {
	{
		key = "s7",
		template = N.resistanceSoldier,
		speaker = N.resistanceSoldier,
		x = -321,
		pose = "down",
		prompts = { inputSpace },
		thanks = "The Resistance doesn't stay down for long. Thanks, friend.",
	},
	{
		key = "s8",
		template = N.resistanceSoldierTwo,
		speaker = N.resistanceSoldier,
		x = 23,
		pose = "down",
		prompts = { inputLeftRight },
		thanks = "Ow, ow, ow... Okay. I owe you one.",
	},
}

local function slapSound(user: User, index: number)
	common.sound(user, `slap{(index - 1) % 4 + 1}`)
end

local function allWoken(state: { [string]: any }?, soldiers: { Soldier }): boolean
	for _, soldier in soldiers do
		if not common.flagOf(state, soldier.key) then
			return false
		end
	end
	return true
end

local function layDown(user: User, soldiers: { Soldier }, floorY: number)
	local state = common.state(user)
	for _, soldier in soldiers do
		local object = core.spawnNpc(user, soldier.template, soldier.x, floorY)
		if object ~= 0 and not common.flagOf(state, soldier.key) then
			user.field:npcAction(object, soldier.pose, lyingMs)
		end
	end
end

local function wakeSoldier(user: User, soldier: Soldier)
	if common.flagOf(common.state(user), soldier.key) then
		return
	end
	for index, prompt in soldier.prompts do
		if not core.input(user, prompt) then
			user:message("The soldier is still out cold. Step back in to try again.")
			return
		end
		slapSound(user, index)
	end
	user:signalInstance("woke", soldier.key)
	common.npcReset(user, soldier.template)
	common.talk(user)
	core.portrait(user, soldier.speaker, soldier.thanks)
	common.done(user)
end

local function soldierAt(soldiers: { Soldier }, key: string): Soldier
	for _, soldier in soldiers do
		if soldier.key == key then
			return soldier
		end
	end
	error(`black heaven act 3 has no soldier {key}`)
end

local function wakePortal(soldiers: { Soldier }, key: string, fieldId: number): (User, Portal) -> ()
	local soldier = soldierAt(soldiers, key)
	return function(user: User, _portal: Portal)
		if user.fieldId ~= fieldId or common.state(user) == nil then
			return
		end
		wakeSoldier(user, soldier)
	end
end

local function rescueStarted(user: User): boolean
	return user:questState(Q.rescue) ~= 0
end

local function crewField(user: User): number
	if not common.seen(user, K.roomOne) then
		return F.hallway
	end
	if not common.rescueRecord(user, R.crewTwo) then
		return F.breach
	end
	if common.rescueRecord(user, R.allSaved) then
		return F.quietHall
	end
	return F.crowd
end

part.enter["enter_350031000"] = function(user: User, _field: Field)
	common.cutscene(user)
	user:setVanish(true)
	user:delay(800)
	user:monologue("\r\n\r\nThe airship the Alliance brought down was not Black Heaven.")
	user:monologue("\r\nThe real Black Heaven is far larger: a fortress the size of an island, hanging in the sky.")
	user:monologue("\r\nBut Francis stole its blueprints from under Gelimer's nose.", true)
	user:setVanish(false)
	core.go(user, F.dawn)
end

part.enter["enter_350031001"] = function(user: User, _field: Field)
	common.cutscene(user)
	user:setVanish(true)
	user:delay(600)
	user:monologue("\r\n\r\nThe next morning, aboard the Lumiere.")
	user:monologue("\r\nThe Maple Alliance gathers to plan its counterattack.", true)
	user:setVanish(false)
	core.go(user, F.briefing)
end

part.enter["enter_350031002"] = function(user: User, _field: Field)
	core.spawnNpc(user, N.cygnus, -300, conferenceFloorY)
	core.spawnNpc(user, N.neinheart, -200, conferenceFloorY)
	core.spawnNpc(user, N.athena, 120, conferenceFloorY, true)
	core.spawnNpc(user, N.claudine, 220, conferenceFloorY, true)
	core.spawnNpc(user, N.kyrin, 320, conferenceFloorY, true)
	common.talk(user)
	core.say(user, N.neinheart, 0, "Thanks to Francis's blueprints, we finally know what we are facing. And we know how to fight it.")
	core.say(user, N.neinheart, 1, "Black Heaven has two weaknesses. First, it is enormous. A target that large cannot cover every angle. It has blind spots.")
	core.say(user, N.neinheart, 0, "Second, all of its power comes from one place: this chamber at the center, the one painted black on the blueprint.")
	core.say(user, N.athena, 0, "What kind of power source could lift something that size off the ground? I don't like not knowing.")
	core.plain(user, N.kyrin, "My pirates can buzz around her guns and keep her busy. A big ship turns slow, matey.")
	core.say(user, N.claudine, 0, "And while they're distracted, the Resistance slips in from the flank. We hit the core and bring the whole thing down.")
	core.say(user, N.cygnus, 0, "Then it's decided. We move at once, before Gelimer realizes what we have.")
	common.done(user)
	common.cutscene(user)
	user:tremble(true, 0, 3)
	common.sound(user, "explosion1")
	user:delay(1200)
	core.go(user, F.attack)
end

part.enter["enter_350031009"] = function(user: User, _field: Field)
	common.cutscene(user)
	user:setVanish(true)
	common.sound(user, "explosion2")
	user:tremble(true, 0, 4)
	user:delay(1500)
	common.sound(user, "explosion4")
	user:monologue("\r\n\r\nMissiles streak out of the dawn sky.")
	common.sound(user, "explosion6")
	user:tremble(true, 0, 4)
	user:monologue("\r\nBlack Heaven has found the Lumiere.", true)
	user:setVanish(false)
	common.enterAt(user, "attack", F.conference)
end

part.enter["enter_350031003"] = function(user: User, _field: Field)
	if common.seen(user, K.conference) then
		user:message("Head out to the Main Ship Deck through the door on the right.")
		return
	end
	core.spawnNpc(user, N.cygnus, -300, conferenceFloorY)
	core.spawnNpc(user, N.neinheart, -200, conferenceFloorY)
	common.talk(user)
	core.say(user, N.neinheart, 1, "Direct hit on the lower decks! They must have spotted us at first light.")
	core.say(user, N.cygnus, 1, "Our soldiers were sleeping down there... Please, go and see to them. I'm counting on you.")
	core.say(user, N.neinheart, 0, "I'll stay here and coordinate the defense. Find Brighton on the main deck. Go!")
	common.done(user)
	common.markSeen(user, K.conference)
	user:message("Head out to the Main Ship Deck through the door on the right.")
end

part.portal["BH3_go004"] = function(user: User, _portal: Portal)
	core.go(user, F.mainDeck)
end

local function startRescue(user: User): boolean
	local rescue = user:quest(Q.rescue)
	if rescue.state ~= 0 then
		return true
	end
	core.spawnNpc(user, N.brightonRescue, -1750, mainDeckFloorY)
	core.spawnNpc(user, N.belleRescue, -1830, mainDeckFloorY)
	common.talk(user)
	core.say(user, N.brightonRescue, 0, "There you are! The missiles tore right through the lower cabins.")
	core.say(user, N.brightonRescue, 0, "We have soldiers quartered down there. Please, check on them. I have to hold the deck.")
	core.say(user, N.belleRescue, 0, "I'm coming with you. Two pairs of hands are better than one in that smoke.")
	local accepted = core.ask(user, N.brightonRescue, 0, "Will you go down to the crew quarters?")
	if accepted then
		core.say(user, N.brightonRescue, 0, "Thank you. The hatch to the waist deck is up on the left. Be careful!")
	end
	common.done(user)
	if not accepted then
		user:message("Talk to Brighton when you're ready.")
		return false
	end
	rescue:forceStart()
	return true
end

part.quest[Q.rescue] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state ~= 0 then
			return
		end
		if startRescue(user) then
			user:message("Head down to the crew quarters through the hatch on the upper left.")
		end
	end,
}

part.enter["enter_350031004"] = function(user: User, _field: Field)
	core.spawnNpc(user, N.brightonRescue, -1750, mainDeckFloorY)
	core.spawnNpc(user, N.belleRescue, -1830, mainDeckFloorY)
	if rescueStarted(user) then
		user:message("Head down to the crew quarters through the hatch on the upper left.")
		return
	end
	if common.seen(user, K.deck) then
		user:message("Talk to Brighton.")
		return
	end
	common.markSeen(user, K.deck)
	if startRescue(user) then
		user:message("Head down to the crew quarters through the hatch on the upper left.")
	end
end

part.portal["BH3_goHall"] = function(user: User, portal: Portal)
	if not startRescue(user) then
		portal:refuse()
		return
	end
	core.go(user, F.waistDeck)
end

part.enter["enter_350031005"] = function(user: User, _field: Field)
	if not rescueStarted(user) then
		core.go(user, F.mainDeck)
		return
	end
	if common.rescueRecord(user, R.allSaved) then
		user:message("The crew quarters are clear. Francis's cell is at the end of the lower hallway.")
		return
	end
	if common.seen(user, K.waist) then
		user:message("The crew quarters are down the stairs on the right.")
		return
	end
	core.spawnNpc(user, N.belleRescue, -200, waistFloorY)
	common.talk(user)
	core.say(user, N.belleRescue, 0, "The fire's spreading below. The crew quarters are down those stairs on the right.")
	core.say(user, N.belleRescue, 0, "If anyone's out cold, wake them up. Slap them if you have to. They'll forgive you later.")
	common.done(user)
	common.markSeen(user, K.waist)
	user:message("The crew quarters are down the stairs on the right.")
end

part.portal["BH3_go006"] = function(user: User, _portal: Portal)
	core.go(user, crewField(user))
end

part.portal["script_out"] = function(user: User, portal: Portal)
	if user.fieldId == F.waistDeck then
		core.go(user, crewField(user))
		return
	end
	if user.fieldId == F.hallway then
		core.go(user, F.waistDeck, "out00")
		return
	end
	portal:refuse()
end

part.enter["enter_350031006"] = function(user: User, _field: Field)
	if common.seen(user, K.roomOne) then
		user:message("Everyone here is awake. Move on through the waist deck.")
		return
	end
	layDown(user, hallwaySoldiers, hallFloorY)
	if common.seen(user, K.hallway) then
		user:message("Wake the soldiers in the hallway, then check Crew Quarters 1.")
		return
	end
	common.talk(user)
	core.say(user, N.belleRescue, 0, "There! Two of ours, flat on the floor. The smoke must have knocked them out.")
	core.say(user, N.belleRescue, 0, "Walk up to them and bring them round. I'll check the doors.")
	common.done(user)
	common.markSeen(user, K.hallway)
	user:message("Wake the soldiers in the hallway, then check Crew Quarters 1.")
end

part.portal["BH3_sArmy1"] = wakePortal(hallwaySoldiers, "s1", F.hallway)
part.portal["BH3_sArmy2"] = wakePortal(hallwaySoldiers, "s2", F.hallway)

part.portal["BH3_inRoom1"] = function(user: User, portal: Portal)
	if not common.seen(user, K.roomOne) and not allWoken(common.state(user), hallwaySoldiers) then
		user:message("Wake the soldiers in the hallway first.")
		portal:refuse()
		return
	end
	core.go(user, F.bedroomOne)
end

part.enter["enter_350031007"] = function(user: User, _field: Field)
	if common.seen(user, K.roomOne) then
		user:message("Crew Quarters 1 is empty now.")
		return
	end
	layDown(user, bedroomOneSoldiers, quartersFloorY)
	if not common.seen(user, K.bedroomOne) then
		common.talk(user)
		core.say(user, N.belleRescue, 0, "Someone's under that bed! Get them out of there.")
		common.done(user)
		common.markSeen(user, K.bedroomOne)
	end
	user:message("Wake the soldier under the bed.")
end

part.portal["BH3_sArmy9"] = wakePortal(bedroomOneSoldiers, "s9", F.bedroomOne)

part.portal["BH3Save_enter"] = function(user: User, _portal: Portal)
	if not common.seen(user, K.roomOne) then
		if not allWoken(common.state(user), bedroomOneSoldiers) then
			core.go(user, F.hallway, "inRoom1")
			return
		end
		common.markSeen(user, K.roomOne)
	end
	core.go(user, crewField(user))
end

part.enter["enter_350031100"] = function(user: User, _field: Field)
	if common.rescueRecord(user, R.crewTwo) then
		user:message("The hallway is clear. Crew Quarters 2 is up ahead.")
		return
	end
	if not common.seen(user, K.breach) then
		common.cutscene(user)
		common.sound(user, "explosion3")
		user:tremble(true, 0, 3)
		user:delay(1000)
		common.done(user)
		common.talk(user)
		core.say(user, N.belleRescue, 0, "They've breached the hull! Black Wings, pouring in from the hold!")
		if common.isPhantom(user) then
			core.me(user, "My Lumiere... They've torn a hole in my beautiful Lumiere. Somebody is going to pay for this.")
		end
		core.say(user, N.belleRescue, 0, "We can't reach the other quarters with them in the way. Clear them out!")
		common.done(user)
		common.markSeen(user, K.breach)
	end
	user:message(`Defeat {breachGoal} Black Wing Henchmen.`)
end

part.portal["BH3_out00"] = function(user: User, _portal: Portal)
	if user.fieldId == F.breach and common.rescueRecord(user, R.crewTwo) then
		core.go(user, F.crowd)
		return
	end
	core.go(user, F.waistDeck, "out00")
end

part.enter["enter_350031200"] = function(user: User, _field: Field)
	if common.rescueRecord(user, R.allSaved) then
		core.go(user, F.quietHall)
		return
	end
	if not common.seen(user, K.crowd) then
		common.talk(user)
		core.say(user, N.belleRescue, 0, "More of them at the far end, and they're not going anywhere. Watch your back.")
		common.done(user)
		common.markSeen(user, K.crowd)
	end
	if not common.seen(user, K.roomTwo) then
		user:message("Crew Quarters 2 is the first door.")
	elseif not common.rescueRecord(user, R.crewThree) then
		user:message(`Defeat {crowdFirstGoal} Black Wing Henchmen.`)
	elseif not common.seen(user, K.roomThree) then
		user:message("Crew Quarters 3 is the second door.")
	else
		user:message(`Defeat {crowdSecondGoal} Black Wing Henchmen.`)
	end
end

part.portal["BH3_inRoom2"] = function(user: User, portal: Portal)
	if common.seen(user, K.roomTwo) then
		user:message("Everyone in Crew Quarters 2 is already safe.")
		portal:refuse()
		return
	end
	if not common.rescueRecord(user, R.crewTwo) then
		portal:refuse()
		return
	end
	core.go(user, F.bedroomTwo)
end

part.portal["BH3_inRoom3"] = function(user: User, portal: Portal)
	if common.seen(user, K.roomThree) then
		user:message("Everyone in Crew Quarters 3 is already safe.")
		portal:refuse()
		return
	end
	if not common.rescueRecord(user, R.crewThree) then
		user:message("The door won't budge. Something heavy fell against it.")
		portal:refuse()
		return
	end
	core.go(user, F.bedroomThree)
end

local function prisonField(user: User): number
	if user:questState(S.helm) == 2 then
		return F.emptyCell
	end
	if common.francisChoice(user) ~= "" then
		return F.pilothouse
	end
	return F.prison
end

part.portal["BH3_inRoom4"] = function(user: User, portal: Portal)
	if user.fieldId == F.crowd and common.rescueRecord(user, R.allSaved) then
		core.go(user, F.quietHall)
		return
	end
	if user.fieldId ~= F.quietHall then
		user:message("The door is jammed shut.")
		portal:refuse()
		return
	end
	if not common.rescueRecord(user, R.allSaved) then
		portal:refuse()
		return
	end
	core.go(user, prisonField(user))
end

part.enter["enter_350031300"] = function(user: User, _field: Field)
	if common.seen(user, K.roomTwo) then
		user:message("Crew Quarters 2 is empty now.")
		return
	end
	layDown(user, bedroomTwoSoldiers, quartersFloorY)
	if not common.seen(user, K.bedroomTwo) then
		common.talk(user)
		core.say(user, N.belleRescue, 0, "Four of them, all Cygnus Knights. Let's get them on their feet.")
		common.done(user)
		common.markSeen(user, K.bedroomTwo)
	end
	user:message("Wake the four soldiers.")
end

part.portal["BH3_sArmy3"] = wakePortal(bedroomTwoSoldiers, "s3", F.bedroomTwo)
part.portal["BH3_sArmy4"] = wakePortal(bedroomTwoSoldiers, "s4", F.bedroomTwo)
part.portal["BH3_sArmy5"] = wakePortal(bedroomTwoSoldiers, "s5", F.bedroomTwo)
part.portal["BH3_sArmy6"] = wakePortal(bedroomTwoSoldiers, "s6", F.bedroomTwo)

part.portal["350031300_out"] = function(user: User, _portal: Portal)
	if not common.seen(user, K.roomTwo) and allWoken(common.state(user), bedroomTwoSoldiers) then
		common.markSeen(user, K.roomTwo)
	end
	core.go(user, F.crowd, "inRoom2")
end

part.enter["enter_350031400"] = function(user: User, _field: Field)
	if common.seen(user, K.roomThree) then
		user:message("Crew Quarters 3 is empty now.")
		return
	end
	layDown(user, bedroomThreeSoldiers, quartersFloorY)
	if not common.seen(user, K.bedroomThree) then
		common.talk(user)
		core.say(user, N.belleRescue, 0, "Resistance uniforms. These two are mine. Wake them up, quickly!")
		common.done(user)
		common.markSeen(user, K.bedroomThree)
	end
	user:message("Wake the two soldiers.")
end

part.portal["BH3_sArmy7"] = wakePortal(bedroomThreeSoldiers, "s7", F.bedroomThree)
part.portal["BH3_sArmy8"] = wakePortal(bedroomThreeSoldiers, "s8", F.bedroomThree)

part.portal["350031400_out"] = function(user: User, _portal: Portal)
	if not common.seen(user, K.roomThree) and allWoken(common.state(user), bedroomThreeSoldiers) then
		common.markSeen(user, K.roomThree)
	end
	core.go(user, F.crowd, "inRoom3")
end

local function completeDummy(quest: Quest)
	if quest.state == 0 then
		quest:forceStart()
	end
	if quest.state ~= 2 then
		quest:forceComplete()
	end
end

part.quest[Q.crewTwo] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		completeDummy(quest)
		if user.fieldId ~= F.breach then
			return
		end
		common.talk(user)
		core.say(user, N.belleRescue, 0, "That's the last of them here... Listen! Someone's shouting from Crew Quarters 2. This way!")
		common.done(user)
		core.go(user, F.crowd)
	end,
}

part.quest[Q.crewThree] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		completeDummy(quest)
		if user.fieldId ~= F.crowd then
			return
		end
		user:balloonMessage("Help! We're trapped in here!", 4)
		user:message("Cries for help are coming from Crew Quarters 3, the second door.")
	end,
}

local function finishRescue(user: User)
	local rescue = user:quest(Q.rescue)
	if rescue.state == 2 and user:questState(S.danger) == 2 then
		return
	end
	if rescue.state == 0 then
		rescue:forceStart()
	end
	rescue:setEx(R.rescued, recordSet)
	if rescue.state ~= 2 then
		rescue:forceComplete()
	end
	core.finishStep(user, S.danger, U.danger)
end

part.quest[Q.allSaved] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		completeDummy(quest)
		if user:questState(S.danger) == 2 then
			return
		end
		if user.fieldId ~= F.crowd then
			finishRescue(user)
			return
		end
		common.talk(user)
		core.say(user, N.belleRescue, 0, "That's all of them. The hallway's ours again!")
		core.say(user, N.belleRescue, 0, "Everyone we woke is hurt. I'll take them up to the infirmary. Follow me as far as the end of the hall.")
		common.done(user)
		finishRescue(user)
		core.go(user, F.quietHall)
	end,
}

part.enter["enter_350031010"] = function(user: User, _field: Field)
	if not common.rescueRecord(user, R.allSaved) then
		core.go(user, crewField(user))
		return
	end
	finishRescue(user)
	if user:questState(S.helm) ~= 0 or common.seen(user, K.quietHall) then
		user:message("Francis's cell is behind the door at the end of the hallway.")
		return
	end
	core.spawnNpc(user, N.belleRescue, -100, hallFloorY)
	common.talk(user)
	core.say(user, N.belleRescue, 0, "Thank you. If you hadn't come down, those soldiers would have choked in the smoke.")
	core.say(user, N.belleRescue, 0, "I'll see you on deck. And don't do anything reckless while I'm gone.")
	common.done(user)
	core.removeNpc(user, N.belleRescue)
	common.talk(user)
	core.say(user, N.francis, 2, "Heeelp! Is anyone out there?! It's getting really, REALLY hot in here!")
	core.me(user, "That voice... It's coming from the cell at the end of the hallway.")
	common.done(user)
	common.markSeen(user, K.quietHall)
	user:message("Check the cell behind the door at the end of the hallway.")
end

local function francisScene(user: User)
	core.spawnNpc(user, N.francis, 420, storageFloorY, true)
	common.npcAction(user, N.francis, "tie", lyingMs)
	common.talk(user)
	core.say(user, N.francis, 2, "You! Thank goodness! The fire's coming through the wall. Let me out, please!")
	core.me(user, "Francis... the Black Wings' puppeteer.")
	core.say(user, N.francis, 3, "I gave you the blueprints, didn't I? I'm on your side! Mostly! Please, I don't want to be a roast!")
	common.done(user)
	core.spawnNpc(user, N.resistanceSoldier, 0, storageFloorY)
	common.cutscene(user)
	user:tremble(true, 0, 3)
	common.sound(user, "tilt")
	user:delay(1200)
	common.done(user)
	common.talk(user)
	core.portrait(user, N.resistanceSoldier, "There you are! The Black Wings have taken the pilothouse! Nobody's at the wheel, we're listing hard!")
	local pick = common.askSelf(user, "Francis is begging, and the ship is tilting. There's no time.", {
		"Release Francis.",
		"Leave him locked up.",
	})
	if pick == 0 then
		common.setFrancisChoice(user, common.francisFreed)
		core.me(user, "Promise me you won't run.")
		core.say(user, N.francis, 1, "Cross my heart! I'll sit right here like a good little prisoner.")
		core.portrait(user, N.resistanceSoldier, "I'll keep my eyes on him. Go, get to the pilothouse!")
	else
		common.setFrancisChoice(user, common.francisLocked)
		core.say(user, N.francis, 2, "You're leaving me?! You heartless... HELP!")
		core.portrait(user, N.resistanceSoldier, "We can't let him burn, even him. I'll pull him out and watch him myself. Go!")
	end
	common.done(user)
	core.removeNpc(user, N.francis)
end

part.enter["enter_350031500"] = function(user: User, _field: Field)
	if common.francisChoice(user) == "" then
		francisScene(user)
	end
	core.step(user, S.helm, false)
	core.go(user, prisonField(user))
end

local function rearmPilothouse(user: User): boolean
	local pilot = user:quest(Q.pilot)
	if pilot.state == 0 and user:questEx(Q.pilot, R.pilotKill) == "" then
		return false
	end
	pilot:removeEx(R.pilotKill)
	pilot:reset()
	return true
end

part.enter["enter_350031600"] = function(user: User, _field: Field)
	if user:questState(S.helm) == 2 then
		core.go(user, F.emptyCell)
		return
	end
	core.step(user, S.helm, false)
	core.spawnNpc(user, N.cygnusSoldier, -300, pilothouseFloorY)
	common.npcAction(user, N.cygnusSoldier, "down", lyingMs)
	rearmPilothouse(user)
	if common.flagOf(common.state(user), "bunniesDone") then
		core.record(user, Q.pilot, R.pilotKill, R.pilotClear)
		user:message("Click the light bulb to take the wheel.")
		return
	end
	if not common.seen(user, K.pilothouse) then
		common.talk(user)
		core.me(user, "Bunnies?! No... Francis's puppets, wearing Black Wing colors. They've got the helm!")
		core.portrait(user, N.cygnusSoldier, "Ugh... They came out of nowhere... Please... the wheel...")
		common.done(user)
		common.markSeen(user, K.pilothouse)
	end
	user:message(`Defeat the {bunnyGoal} Black Wing Bunnies, then take the wheel.`)
end

local function wheelScene(user: User): boolean
	common.talk(user)
	core.me(user, "The wheel's spinning loose. If I can just level her out...")
	common.done(user)
	for turn = 1, wheelTurns do
		while not core.input(user, inputLeftRight) do
			if not common.askPortrait(user, N.cygnusSoldier, "We're still listing! Try the wheel again?") then
				return false
			end
		end
		common.sound(user, "tilt")
		if turn < wheelTurns then
			user:balloonMessage("Steady... a little more!", 2)
		end
	end
	return true
end

part.quest[Q.pilot] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		user:quest(core.quest.inputDone):setEx(R.inputDummy, R.pilotClear)
		completeDummy(quest)
		if user.fieldId ~= F.pilothouse or user:questState(S.helm) == 2 then
			return
		end
		if not wheelScene(user) then
			user:message("Come back to the pilothouse through Francis's cell when you're ready to take the wheel.")
			core.go(user, F.quietHall)
			return
		end
		core.spawnNpc(user, N.kyrin, -480, pilothouseFloorY)
		common.talk(user)
		core.plain(user, N.kyrin, "Ahoy! Hah, look at that, she's sailing level again. Not bad for a landlubber!")
		core.plain(user, N.kyrin, "Leave the helm to me now. Nobody steers this lady better than I do.")
		common.done(user)
		core.finishStep(user, S.helm, U.helm)
		core.go(user, F.emptyCell)
	end,
}

part.enter["enter_350031501"] = function(user: User, _field: Field)
	if user:questState(S.helm) ~= 2 then
		core.go(user, F.quietHall)
		return
	end
	core.spawnNpc(user, N.resistanceSoldier, 300, storageFloorY)
	common.npcAction(user, N.resistanceSoldier, "down", lyingMs)
	common.talk(user)
	core.me(user, "The cell is empty... Francis is gone!")
	if common.freedFrancis(user) then
		core.portrait(user, N.resistanceSoldier, "Sorry... He hit me from behind the moment you left. He said to tell you, 'Thanks for the favor. I'll pay you back.'")
	else
		core.portrait(user, N.resistanceSoldier, "I dragged him out of the fire, and he thanked me by knocking me flat. Slippery little...")
	end
	core.say(user, N.neinheart, 0, "All hands, this is Neinheart. The ship is stable. We carry out the plan now, before Black Heaven fires again. Report to the main deck.")
	common.done(user)
	core.step(user, S.mechanic, false)
	common.enterAt(user, "hangar", F.hangarDeck)
end

local function henchman(index: number): number
	return common.mob.henchmen[(index - 1) % #common.mob.henchmen + 1]
end

local function spawnHenchmen(instance: Instance, fieldId: number, xs: { number }, floorY: number, count: number)
	for index = 1, count do
		local x = xs[math.random(1, #xs)]
		instance:spawnMobs(fieldId, henchman(index + math.random(0, 2)), x, floorY, 1)
	end
end

local function questFlag(instance: Instance, characterId: number, questId: number, key: string): boolean
	return instance:questEx(characterId, questId, key) == recordSet
end

local function countKill(instance: Instance, killerId: number, key: string, goal: number): boolean
	local state = instance.state
	local count = common.numberOf(state, key) + 1
	state[key] = count
	if count < goal and count % killNoticeEvery == 0 then
		instance:message(killerId, `Black Wing Henchmen defeated: {count} / {goal}`)
	end
	return count >= goal
end

local function clearField(instance: Instance, fieldId: number)
	local field = instance:field(fieldId)
	if field ~= nil then
		field:setMobRespawn(false)
	end
	instance:removeMobs(fieldId)
end

local function goalOwner(instance: Instance, killerId: number): number
	if killerId ~= 0 then
		return killerId
	end
	return instance:members()[1] or 0
end

local function onBreachKill(instance: Instance, killerId: number)
	if questFlag(instance, killerId, Q.rescue, R.crewTwo) then
		return
	end
	if countKill(instance, killerId, "breachKills", breachGoal) then
		clearField(instance, F.breach)
		instance:setQuestEx(killerId, Q.rescue, R.crewTwo, recordSet)
		instance:message(killerId, "The breach is clear! Click the light bulb, or head back out the door to reach Crew Quarters 2.")
		return
	end
	local alive = instance:mobCount(F.breach)
	local missing = breachGoal - common.numberOf(instance.state, "breachKills") - alive
	if alive < breachMinAlive and missing > 0 then
		spawnHenchmen(instance, F.breach, breachSpawnX, hallFloorY, math.min(breachRefill, missing))
	end
end

local function onCrowdKill(instance: Instance, killerId: number)
	local actQuest = core.actQuest(common.number)
	local armed = false
	if questFlag(instance, killerId, actQuest, K.roomTwo) and not questFlag(instance, killerId, Q.rescue, R.crewThree) then
		armed = true
		if countKill(instance, killerId, "crowdFirstKills", crowdFirstGoal) then
			instance:setQuestEx(killerId, Q.rescue, R.crewThree, recordSet)
			instance:message(killerId, "The way to Crew Quarters 3 is clear. It's the second door.")
		end
	elseif questFlag(instance, killerId, actQuest, K.roomThree) and not questFlag(instance, killerId, Q.rescue, R.allSaved) then
		armed = true
		if countKill(instance, killerId, "crowdSecondKills", crowdSecondGoal) then
			clearField(instance, F.crowd)
			instance:setQuestEx(killerId, Q.rescue, R.allSaved, recordSet)
			instance:message(killerId, "The hallway is ours! Click the light bulb, or take the door at the far end of the hall.")
			return
		end
	end
	if armed and instance:mobCount(F.crowd) < crowdMinAlive then
		spawnHenchmen(instance, F.crowd, crowdSpawnX, hallFloorY, crowdRefill)
	end
end

local function onPilothouseKill(instance: Instance, templateId: number, killerId: number)
	local state = instance.state
	if templateId ~= common.mob.bunny or state.bunniesDone == true then
		return
	end
	local count = common.numberOf(state, "bunnies") + 1
	state.bunnies = count
	if count >= bunnyGoal then
		state.bunniesDone = true
		instance:setQuestEx(killerId, Q.pilot, R.pilotKill, R.pilotClear)
		instance:message(killerId, "The puppets are down! Click the light bulb to take the wheel.")
	end
end

part.hooks.attack = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.breach then
			if state.breachArmed ~= true and not questFlag(instance, user.id, Q.rescue, R.crewTwo) then
				state.breachArmed = true
				spawnHenchmen(instance, F.breach, breachSpawnX, hallFloorY, breachOpeningWave)
			end
		elseif fieldId == F.pilothouse then
			if state.bunniesSpawned ~= true and instance:questState(user.id, S.helm) ~= 2 then
				state.bunniesSpawned = true
				for _, x in bunnySpawnX do
					instance:spawnMobs(F.pilothouse, common.mob.bunny, x, pilothouseFloorY, 1)
				end
			end
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, _mobId: number)
		local ownerId = goalOwner(instance, killerId)
		if ownerId == 0 then
			return
		end
		if fieldId == F.breach then
			onBreachKill(instance, ownerId)
		elseif fieldId == F.crowd then
			onCrowdKill(instance, ownerId)
		elseif fieldId == F.pilothouse then
			onPilothouseKill(instance, templateId, ownerId)
		end
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		if name == "woke" and type(a) == "string" and #a <= 3 then
			instance.state[a] = true
		end
	end,
}

return part
