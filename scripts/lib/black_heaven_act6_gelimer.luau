--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act6_common")

local F = common.field
local N = common.npc
local S = common.step
local U = common.units
local K = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	hooks = {} :: { [string]: core.Hooks },
}

local coreFloorY = 19
local quartersFloorY = 61
local poisonFloorY = 66
local podDeckY = 8
local corridorSeconds = 20 * 60
local corridorTimer = "corridor"
local duelSeconds = 20
local duelTimer = "duel"
local clearEffect = "monsterPark/clear"
local gasTag = "33265"
local walkSpeed = 80

type CoreScene = { field: number, key: string }

local coreScenes: { CoreScene } = {
	{ field = F.lotusWakes, key = K.lotusWakes },
	{ field = F.forestOfPeace, key = K.forest },
	{ field = F.lastWords, key = K.lastWords },
}

local function nextCoreScene(user: User): number?
	for _, scene in coreScenes do
		if not common.seen(user, scene.key) then
			return scene.field
		end
	end
	return nil
end

local function goOnFromCore(user: User)
	local target = nextCoreScene(user)
	if target ~= nil and target ~= user.fieldId then
		core.go(user, target)
		return
	end
	user:message("Gelimer fled deeper into Black Heaven. The passage on the right leads after him.")
	core.go(user, F.coreHub)
end

local function coreSceneDone(user: User, key: string)
	common.markSeen(user, key)
	goOnFromCore(user)
end

part.enter["enter_350061100"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	if common.seen(user, K.lotusWakes) then
		goOnFromCore(user)
		return
	end
	local lotus = common.spawn(user, N.lotus, 320, coreFloorY, true)
	common.talk(user)
	user:delay(1200)
	common.me(user, "Is it... over? Did I finally stop him?")
	common.say(user, N.lotus, 0, "Where... is this place? Why am I here?")
	common.say(user, N.gelimer, 0, "What are you doing on the floor, Lotus? You are MY weapon. Get up and fight!")
	common.say(user, N.lotus, 1, "I... I don't...")
	common.say(user, N.gelimer, 1, "My test subjects do not get to think for themselves. One little switch, and... hee hee!")
	common.act(user, N.lotus, "torture1")
	user:tremble(false, 0, 2)
	common.say(user, N.lotus, 3, "Aaah... AAAAH!")
	common.me(user, "Gelimer, stop it!")
	common.say(user, N.gelimer, 1, "I can wipe his mind as often as I please. A hundred times! A thousand!")
	common.act(user, N.lotus, "evil")
	common.say(user, N.lotus, 4, "Target... acquired. Eliminate.")
	common.say(user, N.gelimer, 1, "Yes, yes! That's my good little weapon!")
	local orchid = common.spawn(user, N.orchid, -500, coreFloorY)
	common.say(user, N.orchid, 2, "Enough! Keep your filthy hands off Lotus!")
	user.field:npcMove(orchid, "right", 520, walkSpeed)
	common.say(user, N.orchid, 0, "Lotus. It's me. That's enough now.")
	common.say(user, N.lotus, 4, "...Come closer, and I will tear you apart.")
	user.field:npcMove(orchid, "right", 200, walkSpeed)
	user:delay(1500)
	common.act(user, N.lotus, "awake")
	common.say(user, N.lotus, 0, "...Orchid?")
	common.say(user, N.orchid, 0, "It's been a long time, Lotus.")
	core.cinematic(user, "meetagain_1", 30000)
	common.say(user, N.orchid, 1, "It's over. Let's go back to being spirits, just the two of us.")
	common.say(user, N.lotus, 0, "I drifted through Maple World for so long. I called your name again and again, and you never heard me.")
	common.say(user, N.lotus, 1, "At first I only hated whoever did this to us. I wanted revenge.")
	common.say(user, N.lotus, 2, "But when Gelimer made me hurt you... something in me changed. I cried, Orchid. I didn't know I still could.")
	common.say(user, N.lotus, 0, "I want to stay human a little longer. Will you stay with me?")
	common.say(user, N.orchid, 1, "Always. Wherever you go, I go.")
	common.say(user, N.gelimer, 0, "How very touching. And how very tiresome.")
	core.cinematic(user, "meetagain_3", 8000)
	user:fieldSound(common.sound.explosion)
	common.act(user, N.lotus, "dying1")
	common.say(user, N.orchid, 3, "Lotus...? Lotus!")
	common.say(user, N.gelimer, 1, "A failed experiment is nothing but garbage.")
	common.me(user, "Gelimer... you monster...")
	common.say(user, N.gelimer, 0, "Monster? You have wrecked my life's work! Come and find me, if you dare. Hee hee hee!")
	common.spawn(user, N.francisActor, -450, coreFloorY)
	common.say(user, N.francis, 0, "Lady Orchid! Black Heaven is losing altitude! We have to get out of here!")
	common.say(user, N.orchid, 3, "No... Lotus... LOTUS!")
	common.whiteFlash(user, 1200)
	common.done(user)
	common.remove(user, N.francisActor)
	if lotus ~= 0 then
		user.field:removeNpc(lotus)
	end
	coreSceneDone(user, K.lotusWakes)
end

part.enter["enter_350061110"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	if common.seen(user, K.forest) then
		goOnFromCore(user)
		return
	end
	common.spawn(user, N.youngOrchid, 4250, 185)
	common.spawn(user, N.youngLotus, 4380, 185, true)
	common.talk(user)
	user:delay(1000)
	common.plain(user, N.youngOrchid, "Look, Lotus! We have feet now! Real feet!")
	common.plain(user, N.youngOrchid, "Hehe, the grass is so cold! Now we can go anywhere. Pretty clothes, sweet food, all of it!")
	common.plain(user, N.youngLotus, "Orchid... being human scares me a little.")
	common.plain(user, N.youngOrchid, "Still worrying? You're always worrying.")
	common.plain(user, N.youngLotus, "What if this body turns us into something we're not? What if one of us ends up alone?")
	common.plain(user, N.youngOrchid, "Then we'll just disappear together. Easy!")
	common.plain(user, N.youngOrchid, "There's no Orchid without Lotus, and no Lotus without Orchid. Promise you'll stay with me?")
	common.plain(user, N.youngLotus, "If you're happy, Orchid, then I'm happy too.")
	common.fadeBlack(user, 1000)
	common.done(user)
	common.clearBlack(user, 0)
	coreSceneDone(user, K.forest)
end

part.enter["enter_350061120"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	if common.seen(user, K.lastWords) then
		goOnFromCore(user)
		return
	end
	local lotus = common.spawn(user, N.lotus, 40, coreFloorY, true)
	common.spawn(user, N.orchid, -60, coreFloorY)
	common.act(user, N.lotus, "dying2")
	common.talk(user)
	user:delay(1000)
	core.cinematic(user, "meetagain_2", 30000)
	common.say(user, N.lotus, 1, "Orchid... this is the end for me. Take what's left of our power.")
	common.say(user, N.lotus, 0, "Use it however you wish.")
	common.say(user, N.lotus, 2, "Live, Orchid. Live for both of us.")
	common.say(user, N.orchid, 3, "......!!")
	common.act(user, N.lotus, "dying3")
	user:delay(1500)
	common.say(user, N.orchid, 3, "No... don't go!")
	if lotus ~= 0 then
		user.field:removeNpc(lotus)
	end
	common.say(user, N.lotus, 0, "You promised, Orchid.")
	common.say(user, N.orchid, 3, "Don't leave me... please, Lotus, don't go!")
	common.fadeBlack(user, 1500)
	common.done(user)
	common.clearBlack(user, 0)
	coreSceneDone(user, K.lastWords)
end

part.portal["pt_350061000"] = function(user: User, portal: Portal)
	if user.instanceId == 0 then
		portal:refuse()
		return
	end
	local target = nextCoreScene(user)
	if target ~= nil then
		core.go(user, target)
		return
	end
	common.enterAt(user, "corridors", F.hoursLater)
end

local function caption(user: User, text: string, nextField: number)
	common.lock(user)
	user:setVanish(true)
	user:delay(800)
	user:monologue(text, true)
	user:delay(800)
	user:setVanish(false)
	core.go(user, nextField)
end

part.enter["enter_350061130"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	caption(user, "\r\n\r\nTwenty hours since the assault on Black Heaven began...", F.aboveEdelstein)
end

part.enter["enter_350061140"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	caption(user, "\r\n\r\n...high in the sky above Edelstein.", F.corridorHub)
end

local corridorNext: { [number]: number } = {
	[F.corridor2] = F.corridor3,
	[F.corridor3] = F.corridor4,
}

local corridorBack: { [number]: number } = {
	[F.corridor2] = F.corridorHub,
	[F.corridor3] = F.corridor2,
	[F.corridor4] = F.corridor3,
}

local killMaps = { F.corridor2, F.corridor3, F.corridor4 }

part.enter["enter_350062000"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	if core.flagOf(state, "corridorsDone") then
		user:message("The corridors are clear. Head through the door on the right to reach Gelimer.")
	elseif core.flagOf(state, "corridorFailed") then
		user:message("More Xenoroids have locked down the corridors. Enter on the right to fight through again.")
	else
		user:message("Gelimer ran ahead. Fight through the corridors on the right within 20 minutes.")
	end
end

part.portal["pt00_350062000"] = function(user: User, _portal: Portal)
	local state = common.state(user)
	if state == nil or state.corridorHint == true then
		return
	end
	user:signalInstance("corridorHint")
	user:balloonMessage("Xenoroids... He left his toys behind to slow me down.", 3)
end

part.portal["350062000_in00"] = function(user: User, portal: Portal)
	local state = common.state(user)
	if state == nil or user.fieldId ~= F.corridorHub then
		portal:refuse()
		return
	end
	if core.flagOf(state, "corridorsDone") then
		common.next(user, "quarters")
		return
	end
	if core.flagOf(state, "corridorFailed") then
		common.enterAt(user, "corridors", F.corridor2)
		return
	end
	core.go(user, F.corridor2)
end

local function enterKillMap(user: User, field: Field)
	local state = common.state(user)
	if state == nil or table.find(killMaps, field.id) == nil then
		return
	end
	field:setMobRespawn(false)
	local remaining = corridorSeconds
	local deadline = state.corridorDeadline
	if type(deadline) == "number" then
		remaining = math.max(1, deadline - os.time())
	end
	user:showClock(remaining)
	if field:mobCount() > 0 then
		user:message("Defeat every Xenoroid in the corridor to move on.")
	end
end

part.enter["enter_350062110"] = enterKillMap
part.enter["enter_350062130"] = enterKillMap
part.enter["enter_350062150"] = enterKillMap

part.portal["350062110_east"] = function(user: User, portal: Portal)
	if common.state(user) == nil or table.find(killMaps, user.fieldId) == nil then
		portal:refuse()
		return
	end
	if user.field:mobCount() > 0 then
		user:message("You must eliminate all the monsters first.")
		portal:refuse()
		return
	end
	local nextField = corridorNext[user.fieldId]
	if nextField ~= nil then
		core.go(user, nextField)
		return
	end
	user:signalInstance("corridorsDone")
	common.next(user, "quarters")
end

part.portal["350062110_west"] = function(user: User, portal: Portal)
	local back = corridorBack[user.fieldId]
	if common.state(user) == nil or back == nil then
		portal:refuse()
		return
	end
	core.go(user, back)
end

local function killMapUsers(instance: Instance): { number }
	local ids: { number } = {}
	for _, fieldId in killMaps do
		local field = instance:field(fieldId)
		if field ~= nil then
			for _, entry in field:users() do
				table.insert(ids, entry.id)
			end
		end
	end
	return ids
end

part.hooks.corridors = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		local state = instance.state
		if fieldId ~= F.corridor2 or state.corridorRunning == true or state.corridorsDone == true then
			return
		end
		state.corridorRunning = true
		state.corridorFailed = false
		state.corridorDeadline = os.time() + corridorSeconds
		instance:setTimer(corridorTimer, corridorSeconds)
	end,
	onMobDie = function(instance: Instance, _templateId: number, fieldId: number, _killerId: number, _mobId: number)
		if table.find(killMaps, fieldId) == nil then
			return
		end
		local key = `clear{fieldId}`
		if instance.state[key] == true or instance:mobCount(fieldId) > 0 then
			return
		end
		instance.state[key] = true
		instance:screenEffect(fieldId, clearEffect)
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if name ~= corridorTimer or state.corridorRunning ~= true or state.corridorsDone == true then
			return
		end
		state.corridorRunning = false
		state.corridorFailed = true
		state.corridorDeadline = nil
		for _, id in killMapUsers(instance) do
			instance:message(id, "Time is up. The Xenoroids drive you back to the corridor entrance.")
			instance:warp(id, F.corridorHub, 0)
		end
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, _a: any, _b: any, _c: any, _d: any)
		local state = instance.state
		if name == "corridorHint" then
			state.corridorHint = true
		elseif name == "corridorsDone" then
			state.corridorsDone = true
			state.corridorRunning = false
			state.corridorDeadline = nil
			instance:cancelTimer(corridorTimer)
		end
	end,
}

part.enter["enter_350062100"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	if common.seen(user, K.quarters) then
		user:message("Gelimer escaped through the door on the right. After him!")
		return
	end
	common.spawn(user, N.gelimerActor, 2350, quartersFloorY, true)
	common.talk(user)
	user:delay(800)
	common.me(user, "#rGelimer!#k")
	common.say(user, N.gelimer, 1, "Hee hee hee.")
	common.me(user, "Wait... is that a gas mask?!")
	common.say(user, N.gelimer, 0, "You fool.")
	common.done(user)
	core.go(user, F.gasRoom)
end

part.enter["enter_350062170"] = function(user: User, field: Field)
	if user.instanceId == 0 then
		return
	end
	field:setTaggedObjectVisible(gasTag, false)
	common.spawn(user, N.gelimerActor, 300, poisonFloorY, true)
	common.talk(user)
	user:delay(800)
	common.say(user, N.gelimer, 1, "Did you honestly believe I'd be waiting here with a pot of tea?")
	field:setTaggedObjectVisible(gasTag, true, true)
	user:fieldSound(common.sound.gas)
	user:delay(1500)
	user:balloonMessage("Ugh...!", 2)
	user:delay(1500)
	common.me(user, "#rYou... ugh...!#k")
	common.say(user, N.gelimer, 0, "That's quite enough out of you. This is a very important moment.")
	common.say(user, N.gelimer, 1, "There, do you hear it? The lovely sound of my bombs taking flight.")
	common.say(user, N.gelimer, 0, "I will blast that crude human notion of 'feelings' right out of this world.")
	common.say(user, N.gelimer, 1, "Behold the next step in evolution!")
	common.fadeBlack(user, 1000)
	common.done(user)
	common.clearBlack(user, 0)
	core.go(user, F.edelsteinDark)
end

part.enter["enter_350062171"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	common.talk(user)
	user:delay(800)
	common.plain(user, N.cutie, "Teacher, why has the whole sky gone black?")
	common.plain(user, N.elex, "Gelimer... What have you done?")
	common.done(user)
	core.go(user, F.edelsteinBombs)
end

part.enter["enter_350062172"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	common.talk(user)
	user:delay(600)
	core.still(user, "BH_pic1", 4000)
	common.plain(user, N.elex, "#rIt's Black Heaven!#k")
	user:blind(true, 255, 0, 0, 0, 500)
	common.say(user, N.neinheart, 0, "All units, to your stations!")
	common.say(user, N.neinheart, 1, "Not one of Gelimer's bombs may reach the ground. Burst them in the air!")
	user:blind(false, 0, 0, 0, 0, 500)
	common.done(user)
	core.go(user, F.amongClouds)
end

part.enter["enter_350062173"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	common.talk(user)
	user:delay(800)
	common.say(user, N.checky, 0, "There are too many of them! We can't possibly...")
	common.say(user, N.checky, 0, "If we don't stop them right now...!")
	user:fieldSound(common.sound.explosion)
	user:tremble(true, 0, 2)
	common.say(user, N.claudine, 2, "Augh!")
	common.say(user, N.claudine, 3, "#rGelimer! YOU!#k")
	common.done(user)
	common.lock(user)
	user:setVanish(true)
	user:monologue("\r\n\r\nThen a dark light tore across the sky.")
	user:monologue("\r\nOne after another, Gelimer's bombs burst high above the clouds.", true)
	user:delay(800)
	user:setVanish(false)
	core.go(user, F.orchidVow)
end

part.enter["enter_350062200"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	common.spawn(user, N.orchidActor, 180, coreFloorY)
	common.spawn(user, N.francisActor, 40, coreFloorY)
	common.talk(user)
	user:delay(800)
	common.say(user, N.francis, 1, "Lady Orchid...!")
	common.say(user, N.orchid, 0, "Go and hide, Francis.")
	common.say(user, N.orchid, 2, "With the power Lotus left me, I'll finish Gelimer once and for all.")
	common.done(user)
	common.markSeen(user, K.quarters)
	common.next(user, "poison")
end

part.portal["out00_350062100"] = function(user: User, portal: Portal)
	if user.instanceId == 0 or not common.seen(user, K.quarters) then
		portal:refuse()
		return
	end
	common.next(user, "poison")
end

part.enter["enter_350062400"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	if common.seen(user, K.poisonTalk) then
		user:message("Gelimer waits through the door. Face him.")
		return
	end
	common.spawn(user, N.gelimerActor, 250, poisonFloorY, true)
	common.talk(user)
	user:delay(800)
	common.say(user, N.gelimer, 0, "No... no, no, no! My bombs! Every last one of them?!")
	common.say(user, N.gelimer, 1, "Oh, CURSE IT ALL!")
	common.me(user, "Looks like your grand plan went up in smoke, Gelimer.")
	common.say(user, N.gelimer, 0, "Hah! A trifling setback. Worry about yourself instead.")
	common.say(user, N.gelimer, 1, "The Retoxin should be biting nicely by now, hmm?")
	common.say(user, N.gelimer, 0, "The only antidote is right here in my hand. Grovel nicely, and perhaps I'll share it.")
	common.say(user, N.gelimer, 1, "Or fight me! Come on, show me what you can do in the grip of my genius!")
	common.done(user)
	common.markSeen(user, K.poisonTalk)
	core.go(user, F.duel)
end

part.enter["enter_350062410"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	common.spawn(user, N.gelimerActor, 150, poisonFloorY, true)
	user:setForcedStat({ speed = 30, jump = 70 })
	user:balloonMessage("My body... it won't move right...", 3)
	user:message("The Retoxin burns through your veins. Fight Gelimer anyway!")
end

local function spawnPodRoom(user: User)
	common.spawn(user, N.escapeShip, 590, podDeckY, true)
	common.spawn(user, N.lever, 360, poisonFloorY)
end

local function podTalk(user: User)
	common.spawn(user, N.gelimerActor, 120, poisonFloorY, true)
	common.talk(user)
	user:delay(800)
	common.me(user, "Augh... Gelimer...")
	common.say(user, N.gelimer, 0, "Why do you primitive creatures always struggle so?")
	common.say(user, N.gelimer, 1, "I only wanted to improve you! To drag you up out of your squalor!")
	common.me(user, "Improve us? You made Vita cry!")
	common.say(user, N.gelimer, 0, "Vita? Should that name mean something to me?")
	common.me(user, "You... you horrible...!")
	core.choice(user, N.gelimer, 1, "Then get down on your knees and beg, and this antidote is yours.", {
		"I'll never beg to you.",
		"Please... have mercy, Gelimer.",
	})
	common.act(user, N.gelimerActor, "anti")
	common.say(user, N.gelimer, 1, "Oh, how touching. Here, catch!")
	user:delay(1200)
	common.say(user, N.gelimer, 1, "Oops! And now the only antidote is gone, GONE! Hee hee hee!")
	common.say(user, N.gelimer, 0, "No matter. Next time I'll simply build bigger bombs.")
	common.say(user, N.gelimer, 0, "My great work will be finished, whatever it costs!")
	common.say(user, N.gelimer, 1, "Xenoroids! Hold this fool down.")
	common.spawn(user, N.xenoroidA, -40, poisonFloorY)
	common.spawn(user, N.xenoroidB, -300, poisonFloorY)
	common.act(user, N.xenoroidA, "summon")
	common.act(user, N.xenoroidB, "summon")
	user:fieldSound(common.sound.explosion)
	user:delay(1500)
	common.say(user, N.gelimer, 0, "Computer! Self-destruct every Xenoroid in two minutes.")
	common.say(user, N.gelimer, 1, "Farewell!")
	common.remove(user, N.gelimerActor)
	common.act(user, N.escapeShip, "siege")
	user:delay(1500)
	common.say(user, N.gelimer, 0, "What? What is this?")
	common.portrait(user, N.xenoroidA, "Father...")
	common.say(user, N.gelimer, 0, "Get off! Off, I said! Only I get to escape!")
	common.portrait(user, N.xenoroidA, "Take us with you... Father...")
	common.say(user, N.gelimer, 0, "I removed the survival instinct from every one of you!")
	common.portrait(user, N.xenoroidA, "Don't... leave us...")
	common.say(user, N.gelimer, 0, "You are machines! You follow my orders to the letter! ...Don't you?")
	common.me(user, "(They look ready to blow...)")
	common.me(user, "(That lever, right by the pod...)")
	common.done(user)
	common.markSeen(user, K.podTalk)
end

part.enter["enter_350062500"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	user:resetForcedStat()
	spawnPodRoom(user)
	if not common.seen(user, K.podTalk) then
		podTalk(user)
	end
	user:message("Drag yourself to the lever on the right and pull it!")
end

local function launchPod(user: User)
	common.talk(user)
	common.act(user, N.lever, "on")
	user:fieldSound(common.sound.lever)
	common.say(user, N.gelimer, 1, "NO!")
	common.act(user, N.escapeShip, "fire")
	user:tremble(true, 0, 3)
	user:delay(2500)
	common.done(user)
	core.go(user, F.podLaunch)
end

part.portal["pt00_350062500"] = function(user: User, _portal: Portal)
	if common.state(user) == nil or user.fieldId ~= F.escapePod then
		return
	end
	if not common.seen(user, K.podTalk) then
		user:resetForcedStat()
		spawnPodRoom(user)
		podTalk(user)
	end
	common.talk(user)
	common.say(user, N.gelimer, 0, "Wait! Don't you dare touch that lever!")
	common.me(user, "(My arms barely move... Push!)")
	common.done(user)
	while not core.input(user, 0) do
		if not common.ask(user, "The lever won't budge. Throw your weight against it again?") then
			user:message("Talk to Epic in the Conference Room when you want to try again.")
			core.go(user, core.hub)
			return
		end
	end
	launchPod(user)
end

part.enter["enter_350062501"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	common.lock(user)
	user:delay(800)
	core.still(user, "gal", 3850)
	user:delay(4000)
	core.go(user, F.podBurst)
end

part.enter["enter_350062600"] = function(user: User, _field: Field)
	if user.instanceId == 0 then
		return
	end
	if user:questState(S.gelimer) ~= 2 then
		common.lock(user)
		user:delay(1500)
		user:fieldSound(common.sound.explosion)
		user:delay(1500)
		common.fadeBlack(user, 800)
		common.done(user)
		common.clearBlack(user, 0)
		core.finishStep(user, S.gelimer, U.gelimer)
		core.step(user, S.ending, false)
	end
	common.next(user, "escape")
end

part.hooks.poison = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		if fieldId == F.duel and instance.state.duelArmed ~= true then
			instance.state.duelArmed = true
			instance:setTimer(duelTimer, duelSeconds)
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name ~= duelTimer then
			return
		end
		instance.state.duelArmed = false
		local field = instance:field(F.duel)
		if field == nil then
			return
		end
		for _, entry in field:users() do
			instance:warp(entry.id, F.escapePod, 0)
		end
	end,
}

return part
