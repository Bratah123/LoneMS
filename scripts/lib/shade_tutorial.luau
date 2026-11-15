--!strict
-- The Shade tutorial: Temple of Time, the fox kits, 38002, 38003, 38996-38998
local direction = require("lib/direction")
local shade = require("lib/shade")

local tutorial = {}

tutorial.templeEvent = "shade_temple"
tutorial.consciousnessEvent = "shade_consciousness"

tutorial.templeFields = {
	shade.field.templeHub,
	shade.field.templeEntrance,
	shade.field.templeCorridor,
	shade.field.blackMageTemple,
	shade.field.decorativeMap,
	shade.field.sealingTemple,
}

tutorial.consciousnessFields = {
	shade.field.consciousness,
	shade.field.foxTreeTutorial,
	shade.field.foxPointPath,
}

-- game::field::kSharedInstance, the instance id of a field nobody owns
local kSharedInstance = 0

-- Record 38900: "1" after the Void Priests and again once sealed
local priestsDefeated = "1"
local kitsMet = "2"
-- Record 38907: the hub step after the Black Mage and after the seals
local blackMageMet = "2"
local sealsActivated = "3"

-- 38003's npcSpeech neighbors and the Altair piece each one gives
tutorial.neighborGift = {
	[shade.npc.timber] = shade.item.altairShoes,
	[shade.npc.compass] = shade.item.altairHairTie,
	[shade.npc.patience] = shade.item.altairRobe,
	[shade.npc.brook] = shade.item.altairGloves,
}

local voidPriests = {
	{ npc = 2159442, x = 770 },
	{ npc = 2159443, x = 970 },
	{ npc = 2159444, x = 1170 },
}
local voidPriestY = 50

local kits = {
	{ npc = shade.npc.moonbeamKit, x = 200 },
	{ npc = shade.npc.twitch, x = 40 },
	{ npc = shade.npc.lumps, x = -30 },
	{ npc = shade.npc.sally, x = -100 },
	{ npc = shade.npc.sniffs, x = 260 },
}
local kitY = -145

-- The particle targets. Each Map.wz Seal Stone 2159448 stands 200 px lower
local seals = {
	{ x = 600, y = -510 },
	{ x = -600, y = -510 },
	{ x = 150, y = -720 },
	{ x = -150, y = -720 },
	{ x = 0, y = -280 },
}
local sealStoneDrop = 200
local sealParticle = {
	name = "eunwol_seal",
	x = 0,
	y = -345,
	moveMs = 1500,
	total = 50,
	sprayMin = 2,
	sprayMax = 5,
}

-- The voices around the player in 940200000, BalloonMsg1/0-9 in order
local voices = {
	{ x = 300, y = -210, ms = 3200 },
	{ x = -300, y = -70, ms = 2900 },
	{ x = 300, y = 0, ms = 2600 },
	{ x = -300, y = 70, ms = 2300 },
	{ x = 300, y = 210, ms = 2000 },
	{ x = -300, y = -70, ms = 3200 },
	{ x = 300, y = -210, ms = 2900 },
	{ x = -300, y = 70, ms = 2600 },
	{ x = 300, y = 0, ms = 2300 },
	{ x = 300, y = 210, ms = 2000 },
}

-- Scene2's only layer, effect/tuto/enter, is not in v162 Direction15.img
local prologueScene = "Effect/Direction8.img/lightningTutorial/Scene0"
local prologueMs = 3300
-- eunwolTutorial/Scene1: its last layer starts at 15000 ms
local hubScene1Ms = 16000
local hubScene0Ms = 4000
-- Map/Effect2.img/eunwol/enter, meetfox and gofoxvillage play 3000 ms
local mapEffectMs = 3000

local effect = {
	summoned = "Effect/BasicEff.img/Summoned",
	teleport = "Effect/BasicEff.img/Teleport",
	sealFront = "Effect/Direction15.img/effect/tuto/seal/front",
	sealBack = "Effect/Direction15.img/effect/tuto/seal/back",
	sealStone = "Effect/Direction15.img/effect/tuto/seal/stone",
	waking = "Effect/Direction5.img/effect/mercedesInIce/merBalloon/0",
	twoMoons = "Effect/Direction2.img/effect/chat/nugu/0",
}

local function balloon0(index: number): string
	return `Effect/Direction15.img/effect/story/BalloonMsg0/{index}`
end

local function balloon1(index: number): string
	return `Effect/Direction15.img/effect/story/BalloonMsg1/{index}`
end

-- Buccaneer art for the Void Priest fight: the cast at the player, the hits
local priestStrikes = {
	{ cast = "Skill/512.img/skill/5121007/effect", cast0 = "Skill/512.img/skill/5121007/effect0", hit = "Skill/512.img/skill/5121007/hit/0" },
	{ cast = "Skill/512.img/skill/5121020/effect", cast0 = "Skill/512.img/skill/5121020/effect0", hit = "Skill/512.img/skill/5121020/hit/0" },
}

local function me(text: string): direction.Line
	return { player = true, text = text }
end

local function say(speaker: number, text: string): direction.Line
	return { speaker = speaker, text = text }
end

local function record(user: User, id: number): string
	return shade.getRecord(user, id)
end

local function spawn(user: User, id: number, x: number, y: number): number
	local object = user.field:findNpc(id)
	if object == 0 then
		object = user.field:spawnNpc(id, x, y)
	end
	return object
end

local function remove(user: User, id: number)
	local object = user.field:findNpc(id)
	if object ~= 0 then
		user.field:removeNpc(object)
	end
end

local function travel(user: User, fieldId: number)
	direction.finish(user)
	user:warp(fieldId)
end

local function reachTutorialLevel(user: User)
	if user.level < shade.level.tutorialEnd then
		user:gainExp(user:expToLevel(shade.level.tutorialEnd))
	end
end

-- A 2005 Shade who has not reached Fox Point yet
local function inTutorial(user: User): boolean
	return user.job == shade.job.jr and user:questState(shade.quest.humanLegs) == shade.kNotStarted
end

-- The temple field whose scene plays next, nil once every seal is done
local function templeNext(user: User): number?
	if record(user, shade.record.tutorial) == kitsMet then
		return nil
	end
	local hub = record(user, shade.record.tutorialHub)
	if hub == sealsActivated then
		return shade.field.sealingTemple
	elseif hub == blackMageMet then
		return shade.field.decorativeMap
	elseif record(user, shade.record.tutorial) == priestsDefeated then
		return shade.field.blackMageTemple
	end
	return shade.field.templeEntrance
end

local function isTempleStep(user: User, fieldId: number): boolean
	local nextField = templeNext(user)
	if fieldId == shade.field.templeCorridor then
		return nextField == shade.field.templeEntrance
	end
	return nextField == fieldId
end

-- Moves the Shade into its temple copy at the hub. True when this field plays
local function enterTemple(user: User, fieldId: number): boolean
	if not shade.isShade(user) then
		return false
	end
	if not inTutorial(user) then
		user:warp(shade.field.foxPoint)
	end
	if templeNext(user) == nil then
		user:warp(shade.field.consciousness)
	end
	if user.instanceId == kSharedInstance then
		user:createInstance(tutorial.templeEvent, shade.field.templeHub)
	end
	if fieldId ~= shade.field.templeHub and not isTempleStep(user, fieldId) then
		user:warp(shade.field.templeHub)
	end
	return true
end

-- A direction node of a temple scene that is still playing
local function continueTemple(user: User, fieldId: number): boolean
	return inTutorial(user) and user.instanceId ~= kSharedInstance and user.fieldId == fieldId and isTempleStep(user, fieldId)
end

local function consciousnessReady(user: User): boolean
	return templeNext(user) == nil or templeNext(user) == shade.field.sealingTemple and record(user, shade.record.tutorial) ~= ""
end

-- Moves the Shade into its consciousness copy. True when this field plays
local function enterConsciousness(user: User, entryField: number): boolean
	if not shade.isShade(user) then
		return false
	end
	if not inTutorial(user) then
		user:warp(shade.field.foxPoint)
	end
	if not consciousnessReady(user) then
		user:warp(shade.field.templeHub)
	end
	if user.instanceId == kSharedInstance then
		user:createInstance(tutorial.consciousnessEvent, entryField)
	end
	return true
end

local function prologue(user: User)
	user:delay(500)
	user:monologue("\r\n\r\nA great darkness is covering Maple World.")
	user:monologue("\r\nThe Black Mage wishes to dominate Maple World with overwhelming darkness.")
	user:monologue("\r\nMany feared the Black Mage and his incredible strength, and few dared to oppose him.", true)
	user:monologue("\r\nDespair reigned in Maple World.")
	user:monologue("\r\n\r\n\r\nBut then...")
	user:monologue("\r\nThere came heroes who were bold enough to oppose the Black Mage.", true)
	user:delay(1000)
	user:showReservedEffect(prologueScene, true)
	user:delay(prologueMs)
end

-- eunwol_tuto_illust (927030050): plays the step records 38900 / 38907 name
function tutorial.hub(user: User)
	if not enterTemple(user, shade.field.templeHub) then
		return
	end
	local nextField = templeNext(user) :: number
	direction.begin(user)
	user:setVanish(true)
	user:forcedInput("none")
	if nextField == shade.field.sealingTemple then
		user:showReservedEffect(shade.effect.hubScene1, true)
		user:delay(hubScene1Ms)
	elseif nextField == shade.field.decorativeMap then
		user:showReservedEffect(shade.effect.hubScene0, true)
		user:delay(hubScene0Ms)
	elseif nextField == shade.field.blackMageTemple then
		user:delay(500)
		user:screenEffect(shade.effect.enter)
		user:delay(mapEffectMs + 500)
	else
		prologue(user)
	end
	travel(user, nextField)
end

-- eunwol_tuto_1 (927030000): Phantom and Luminous, then the walk to node 0
function tutorial.entrance(user: User)
	if not enterTemple(user, shade.field.templeEntrance) then
		return
	end
	direction.begin(user, { lock = false })
	user:setVanish(true)
	user:forcedInput("none")
	spawn(user, shade.npc.phantomTuto, 1210, 10)
	spawn(user, shade.npc.luminousTuto, 830, 10)
	user:delay(1000)
	direction.talk(user, {
		say(shade.npc.phantomTuto, "I knew I wasn't going to like you from the start. You're too stuffy."),
		say(shade.npc.luminousTuto, "The feeling is mutual, I assure you."),
		say(shade.npc.phantomTuto, "I'm glad we're on the same page. And yet we were sent here together to wait for the end... Maybe Freud has a better sense of humor than I thought."),
	})
	user:delay(500)
	user:setVanish(false)
	user:showAvatarOriented(effect.summoned)
	user:delay(2000)
	direction.talk(user, {
		me("Who knows, but he might get mad for real if we keep putting off time."),
		say(shade.npc.phantomTuto, "Freud? Mad? Now that's funny."),
		me("More like we won't ever see each other again. I'll head in first, I'm feeling a bad energy."),
	})
	direction.walkTo(user, "left")
end

-- eunwol_tuto_1_1 (927030000 node 0): Phantom leaves, on to the corridor
function tutorial.entranceNode(user: User)
	if not continueTemple(user, shade.field.templeEntrance) then
		return
	end
	user:forcedInput("none")
	user:delay(500)
	user:setVanish(true)
	user:delay(1000)
	direction.cameraTo(user, 1000, 18, 100)
	direction.talk(user, {
		say(shade.npc.phantomTuto, "Don't waste your time moping around up here, staring into the distance. It's not as romantic as it seems..."),
	})
	user:delay(500)
	local phantom = user.field:findNpc(shade.npc.phantomTuto)
	if phantom ~= 0 then
		user.field:npcAction(phantom, "teleportation")
	end
	user:delay(840)
	remove(user, shade.npc.phantomTuto)
	user:delay(500)
	remove(user, shade.npc.luminousTuto)
	travel(user, shade.field.templeCorridor)
end

local function strikePriests(user: User, priests: { number })
	for _, strike in priestStrikes do
		user:showDirectionEffect(strike.cast, 900, -40, -25)
		user:showDirectionEffect(strike.cast0, 810, -40, -25)
		user:fieldSound(shade.sound("Use"))
		for _, priest in priests do
			user.field:npcAction(priest, "hit")
			user:showDirectionEffect(strike.hit, 0, -5, -50, { npc = priest })
		end
		user:fieldSound(shade.sound("Hit"))
	end
end

-- eunwol_tuto_2 (927030010): Aran and the Void Priests
function tutorial.corridor(user: User)
	if not enterTemple(user, shade.field.templeCorridor) then
		return
	end
	direction.begin(user, { lock = false })
	user:setVanish(false)
	user:forcedInput("none")
	user:delay(1000)
	direction.talk(user, {
		say(shade.npc.aranTuto, "...Ugh, Phantom and Luminous are always at it. They're almost literally opposites."),
		me("I think they're perfect for each other. One's a chatterbox and the other is boring. They're like a never-ending stand-up routine."),
		say(shade.npc.aranTuto, "Hah, true that. You know they'd take you apart if they heard you say that. Oh, look, another round of monsters coming."),
	})
	direction.cameraTo(user, 1100, 66, 200)
	local priests: { number } = {}
	for _, priest in voidPriests do
		table.insert(priests, spawn(user, priest.npc, priest.x, voidPriestY))
		user:delay(100)
	end
	user:delay(200)
	direction.cameraHome(user, 200)
	direction.talk(user, { me("Here, I'll take care of them.") })
	user:forcedInput("left")
	direction.cameraTo(user, 1100, 66, 180)
	user:forcedInput("none")
	user:delay(500)
	strikePriests(user, priests)
	user:delay(600)
	for _, priest in priests do
		user.field:npcAction(priest, "die")
	end
	user:delay(2100)
	for _, priest in voidPriests do
		remove(user, priest.npc)
	end
	user:delay(800)
	user:forcedInput("right")
	direction.cameraHome(user, 200)
	user:forcedInput("none")
	user:delay(500)
	direction.talk(user, {
		me("Are you gonna stay?"),
		say(shade.npc.aranTuto, "Yes, somebody's gotta watch this hall. I'm not ready for the Black Mage just yet."),
		me("I'll go in first. See you later."),
		say(shade.npc.aranTuto, "Okay!"),
	})
	direction.walkTo(user, "right")
end

-- eunwol_tuto_2_2 (927030010 node 0): Aran's unease, back to the hub
function tutorial.corridorNode(user: User)
	if not continueTemple(user, shade.field.templeCorridor) then
		return
	end
	user:forcedInput("none")
	user:delay(100)
	user:setVanish(true)
	user:blind(true, 200, 0, 0, 0, 1000)
	user:delay(1000)
	user:monologue("\r\n\r\n\r\nAran felt uneasy.")
	user:monologue("\r\n\r\nSomething made her think that perhaps this was the last time she would see her friend. Was it intuition? Or maybe an omen.", true)
	shade.setRecord(user, shade.record.tutorial, priestsDefeated)
	travel(user, shade.field.templeHub)
end

-- eunwol_tuto_3 (927030020): the sacrifice for the Seal of Time
function tutorial.blackMage(user: User)
	if not enterTemple(user, shade.field.blackMageTemple) then
		return
	end
	direction.begin(user, { lock = false })
	user:setVanish(true)
	user:forcedInput("none")
	local eunWol = spawn(user, shade.npc.eunWol, 215, -85)
	direction.cameraTo(user, 215, -85, 400)
	user:blind(true, 200, 0, 0, 0, 1000)
	user:delay(1000)
	user:monologue("\r\n\r\nThings were looking grim.")
	user:monologue("\r\nThe Black Mage was stronger than anyone expected.")
	user:monologue("\r\nThe heroes could not overcome the incredible power wielded by the Black Mage.", true)
	user:monologue("\r\n\r\n\r\n\r\nThere was only one option left,\r\n\r\n\r\n                        to seal the Black Mage behind the Seal of Time.", true)
	user:blind(false, 0, 0, 0, 0, 1000)
	user:delay(1000)
	direction.talk(user, {
		say(shade.npc.luminousTuto, "I've activated all five seals! ...Now what?"),
		say(shade.npc.freudTuto, "All there is left to do is take the Black Mage's Power of Time. There's just...one catch."),
		say(shade.npc.luminousTuto, "Catch? What kind of catch?"),
		say(shade.npc.freudTuto, "To activate the Seal of Time, we need the time from a person, a #r#eliving person#k#n. Like a sacrifice. Don't make that face. I will do it."),
		say(shade.npc.luminousTuto, "Don't say that! Why would you do that?"),
		say(shade.npc.freudTuto, "Because I made it. Besides, I like the idea of being the big hero for once! I'm tired of cleaning up your messes anyway."),
		say(shade.npc.luminousTuto, "How can you make jokes in this situation? No, I'll do it. I've got nothing to lose."),
		say(shade.npc.freudTuto, "Luminous, I know how you feel, but this..."),
		me("I'll do it."),
		say(shade.npc.freudTuto, "Oh, stop it. We have the fate of Maple World in our hands right now. We can't be getting emotional now."),
		me("That's why I'll do it. You know better than anyone here that your health cannot handle the seal."),
		say(shade.npc.freudTuto, "......"),
		me("Luminous, you're the only one who can activate the seal. We need your power of light to end this."),
		say(shade.npc.luminousTuto, "But we have to sacrifice someone! How can we decide something like that?"),
		me("It's easy. Let me do it. I have no family, no clan, no one to miss me. Except you lot, I suppose."),
		me("Look, we're running out of time. Let's get this over with, and then we can argue about it in the afterlife. Deal?"),
	})
	user:delay(500)
	local luminous = user.field:findNpc(shade.npc.luminousTuto)
	if luminous ~= 0 then
		user.field:npcMove(luminous, "left", 180, 100)
	end
	user:delay(2000)
	direction.npcBalloon(user, eunWol, balloon0(0), 2000)
	user:delay(2500)
	direction.npcBalloon(user, eunWol, balloon0(1), 2000)
	user:delay(2000)
	if luminous ~= 0 then
		direction.npcBalloon(user, luminous, balloon0(2), 2000)
		user:delay(2000)
		direction.npcBalloon(user, luminous, effect.teleport, 0, 0, 0)
		user.field:npcShow(luminous, false)
	end
	user:delay(300)
	direction.cameraHome(user, 400)
	remove(user, shade.npc.eunWol)
	user:setVanish(false)
	user:showAvatarOriented(effect.teleport)
	user:delay(1000)
	direction.talk(user, { me("All right, let's do this.") })
	user:delay(500)
	shade.setRecord(user, shade.record.tutorialHub, blackMageMet)
	travel(user, shade.field.templeHub)
end

-- OnInGameDirectionEvent 0x8F8306 case 2: npc 0 + screen layer, no origin
local function sealStoneAt(user: User, seal: { x: number, y: number })
	user:showDirectionEffect(effect.sealStone, 0, seal.x, seal.y + sealStoneDrop, { z = 0, npc = 0, screenLayer = true })
end

local function castSeal(user: User)
	user:fieldSound(shade.sound("seal"))
	user:showAvatarOriented(effect.sealFront)
	user:showAvatarOriented(effect.sealBack)
end

local function sealParticleTo(user: User, seal: { x: number, y: number })
	user:moveParticle(sealParticle.name, sealParticle.x, sealParticle.y, seal.x, seal.y, sealParticle.moveMs, sealParticle.total, sealParticle.sprayMin, sealParticle.sprayMax)
end

-- eunwol_tuto_3_5 (927030030): the five seals, one by one
function tutorial.seals(user: User)
	if not enterTemple(user, shade.field.decorativeMap) then
		return
	end
	direction.begin(user)
	user:setVanish(false)
	user:forcedInput("none")
	user:delay(1000)
	for _, seal in seals do
		castSeal(user)
		user:delay(300)
		user:fieldSound(shade.sound("particle"))
		sealParticleTo(user, seal)
		user:delay(sealParticle.moveMs)
		user:fieldSound(shade.sound("seal_stone"))
		sealStoneAt(user, seal)
		user:delay(if seal.x == 0 then 600 else 1000)
	end
	shade.setRecord(user, shade.record.tutorialHub, sealsActivated)
	travel(user, shade.field.templeHub)
end

-- eunwol_tuto_5 (927030040): every seal at once, then the darkness
function tutorial.sealing(user: User)
	if not enterTemple(user, shade.field.sealingTemple) then
		return
	end
	direction.begin(user)
	user:setVanish(false)
	user:forcedInput("none")
	user:delay(1000)
	castSeal(user)
	user:fieldSound(shade.sound("particle"))
	for _, seal in seals do
		sealParticleTo(user, seal)
	end
	user:delay(sealParticle.moveMs)
	for _, seal in seals do
		sealStoneAt(user, seal)
	end
	user:delay(600)
	user:setVanish(true)
	user:delay(1000)
	direction.balloon(user, balloon0(3), 2000)
	shade.setRecord(user, shade.record.tutorial, priestsDefeated)
	user:delay(2000)
	user:blind(true, 255, 0, 0, 0, 0)
	travel(user, shade.field.consciousness)
end

local function wakeInDarkness(user: User)
	user:delay(3000)
	direction.talk(user, {
		me("......"),
		me("Did I...die?"),
		me("......"),
		me("I guess there is no afterlife. Freud will be pretty disappointed."),
		me("......"),
	})
	user:delay(2000)
	for index, voice in voices do
		user:showDirectionEffect(balloon1(index - 1), voice.ms, voice.x, voice.y)
		user:delay(if index == 5 or index == #voices then 2000 else 300)
		if index == 5 then
			direction.talk(user, { me("What's that sound?") })
			user:delay(500)
		end
	end
	direction.talk(user, { me("It's getting loud. Maybe it's them. Maybe I'm not ready to go to the afterlife just yet.") })
	user:blind(true, 250, 240, 240, 240, 3000)
	user:delay(3000)
	user:blind(false, 0, 0, 0, 0, 1000)
	user:delay(1000)
	user:screenEffect(shade.effect.meetFox)
	user:delay(mapEffectMs + 200)
	reachTutorialLevel(user)
end

-- eunwol_tuto_6 (940200000): the waking voices, level 10, or the way to town
function tutorial.consciousness(user: User)
	if not enterConsciousness(user, shade.field.consciousness) then
		return
	end
	direction.begin(user, { lock = false })
	user:setVanish(true)
	user:forcedInput("none")
	if record(user, shade.record.tutorial) == kitsMet then
		user:screenEffect(shade.effect.goFoxVillage)
		user:delay(mapEffectMs)
	else
		wakeInDarkness(user)
	end
	user:setVanish(false)
	travel(user, shade.field.foxTreeTutorial)
end

local function spawnKits(user: User)
	for _, kit in kits do
		spawn(user, kit.npc, kit.x, kitY)
	end
end

local function removeKits(user: User)
	for _, kit in kits do
		remove(user, kit.npc)
	end
end

local function meetKits(user: User)
	user:forcedInput("down")
	user:delay(2000)
	direction.balloon(user, effect.waking, 2000)
	user:delay(3000)
	user:forcedInput("up")
	user:delay(1000)
	user:forcedInput("none")
	direction.talk(user, {
		me("W-where is this...?"),
		say(shade.npc.sniffs, "Ooh! It woke up, it's up!"),
		say(shade.npc.sally, "It even spoke! It knows how to speak!"),
		say(shade.npc.twitch, "Did you see that? Its eyes are round!"),
		say(shade.npc.lumps, "It's so huge! Maybe we'll get eaten!"),
		me("Ugh..."),
		say(shade.npc.twitch, "Hey, I think it's sick. Ask it if it's hurt."),
		say(shade.npc.lumps, "Why do you keep budging me? I'm scared."),
		say(shade.npc.moonbeamKit, "You scaredy-cats! Move over. Hey, you! You okay?"),
		me("Yeah, I'm feeling okay. It's howling in my head. But where is this? Who are you...?"),
		say(shade.npc.moonbeamKit, "We're the Pointy-Ear Foxes. We live here. Who are you? How'd you get here? This is our territory."),
		me("(Pointy-Ear Foxes? An unknown race? They do resemble foxes, with those ears and tails.)"),
		me("I'm a human. I just came from near the Temple of Time, where is this near?"),
		say(shade.npc.moonbeamKit, "Human? Temple of Time? Never heard of those before."),
		me("(Not know the Temple of Time? How far did I come? Where is this...)"),
	})
	user:showDirectionEffect(effect.twoMoons, 2000, 20, -80)
	user:delay(2500)
	direction.talk(user, {
		me("T-two moons?!"),
		say(shade.npc.moonbeamKit, "...There's always two moons. Human, you feelin' okay?"),
		me("Always two moons? That's not possible! And my level is... #r#e10#k#n?! What happened...??"),
		say(shade.npc.sniffs, "I knew it! Something was off from its earless looks. It must be...stupid!"),
		say(shade.npc.sally, "Maybe that's why it got abandoned. Oh, poor thing..."),
		say(shade.npc.moonbeamKit, "We have no choice, let's take it back to the town."),
		say(shade.npc.lumps, "But the adults will be mad if we bring in an outsider."),
		say(shade.npc.moonbeamKit, "But we can't just leave it here. I'll take full responsibility. Let's go!"),
	})
	shade.setRecord(user, shade.record.tutorial, kitsMet)
	removeKits(user)
	travel(user, shade.field.consciousness)
end

local function followKits(user: User)
	direction.talk(user, {
		me("What are you doing?"),
		say(shade.npc.twitch, "Whoa! No tail! For reals!"),
		say(shade.npc.sally, "You're so mean. Mama said not to make fun of unlucky people."),
		me("Huh... What?"),
		say(shade.npc.sniffs, "Moonbeam, we'll get going first. You bring it to town."),
	})
	user:delay(1000)
	for _, kit in kits do
		if kit.npc ~= shade.npc.moonbeamKit then
			remove(user, kit.npc)
		end
	end
	user:delay(1000)
	direction.talk(user, { say(shade.npc.moonbeamKit, "'Kay. Let's go, human.") })
	user:delay(1000)
	remove(user, shade.npc.moonbeamKit)
	travel(user, shade.field.foxPointPath)
end

-- eunwol_tuto_7 (940200010): the fox kits find the Shade
function tutorial.foxTree(user: User)
	if not enterConsciousness(user, shade.field.consciousness) then
		return
	end
	local progress = record(user, shade.record.tutorial)
	if progress ~= priestsDefeated and progress ~= kitsMet then
		user:warp(shade.field.consciousness)
	end
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	spawnKits(user)
	if progress == kitsMet then
		followKits(user)
	else
		meetKits(user)
	end
end

-- map940200060 (940200060): Moonbeam runs ahead, 38000 starts
function tutorial.foxPointPath(user: User)
	if not shade.isShade(user) or user:questState(shade.quest.humanLegs) ~= shade.kNotStarted then
		return
	end
	if user.job == shade.job.jr and record(user, shade.record.tutorial) ~= kitsMet then
		user:warp(shade.field.consciousness)
	end
	if user.instanceId == kSharedInstance then
		user:createInstance(tutorial.consciousnessEvent, shade.field.foxPointPath)
	end
	direction.begin(user, { lock = false })
	user:setVanish(false)
	local moonbeam = spawn(user, shade.npc.moonbeamKit, 10, 20)
	user:delay(100)
	user.field:npcMove(moonbeam, "right", 250, 100)
	user:forcedInput("right")
	user:delay(4500)
	user.field:npcMove(moonbeam, "left", 70, 100)
	user:forcedInput("none")
	user:delay(2000)
	direction.talk(user, {
		say(shade.npc.moonbeamKit, "Are all humans this slow? Is it because you don't have a tail?"),
		say(shade.npc.moonbeamKit, "Ughh! You're too slow. I'm gonna go first. We're almost there and there's nothing too dangerous out here, so just follow me. Just follow this path. Don't go running off, okay? Good human, see you soon!"),
	})
	user.field:npcMove(moonbeam, "right", 510, 100)
	user:delay(3000)
	direction.talk(user, { me("...Wow. Kid has some nerve dragging me to her town then to head off on her own. I might as well follow her, I'm pretty lost here.") })
	user:message("Press the left and right keys to move.", "gameDesc")
	remove(user, shade.npc.moonbeamKit)
	reachTutorialLevel(user)
	user:quest(shade.quest.humanLegs):forceStart()
	direction.finish(user)
end

-- q38002s: Moonbeam names the Shade, who becomes a 2500
function tutorial.newName(npc: Npc, user: User, quest: Quest)
	local moonbeam = npc:speaker(shade.npc.moonbeam)
	local player = { playerSpeaks = true }
	npc:sayNext("So, your name is Human, right? That's rather silly. You don't see any foxes named Fox, now do you?")
	npc:sayNext("No, my name is... (What was it that Freud used to call me?)", player)
	npc:sayNext("Now, now, don't strain yourself. I doubt you can give yourself a very good name. Here, leave it to me. Hm... You're a stranger we found in the woods... Mystery? Oddity? Ooh, how about Muddle? I always thought Muddle would be a great...")
	npc:sayNext("No, look, I have my own-", player)
	moonbeam:sayNext("Geez, Grandpa! Those are terrible names! We have to name 'em something cool. Besides, I found 'em, so I get to name 'em. Now... You're all dark and mysterious, so I'm gonna call you Shade. How about that? You're the perfect compliment to a Moonbeam!")
	npc:sayNext("That seems a little...dark. You sure you don't like Muddle?")
	npc:sayNext("I'll go with Shade.", player)
	npc:sayNext("To each his own, I guess... So be it. I recognize you as Shade from this moment forward. That's going to take a little getting used to.")
	if not npc:askAccept("So Shade, why don't you take a look around the house you'll be staying at? Might need some cleaning, seeing how it's been vacant for years.") then
		npc:sayOk("No, no, it's no problem at all. The owner of the house has been gone for years. Just as well that someone get some use out of it.")
		return
	end
	if not quest:start() then
		return
	end
	if user.job == shade.job.jr then
		user:setJob(shade.job.first)
	end
	if user:skillLevel(shade.skill.swiftStrike) == 0 then
		user:teachSkill(shade.skill.swiftStrike, 0, shade.skillMaster)
	end
	npc:sayNext("Follow the path to the right and you'll see a house with a large pot. That's the one. Make yourself at home, my tasty friend.")
	npc:sayNext("(Whew...)", player)
	npc:sayNext("(I'm not nearly as strong as I was before. But it looks like I've still got it, so I should be okay for now.)", player)
	npc:sayOk("(Now, let's head to that 'house'.)", player)
end

local neighborLines: { [number]: { direction.Line } } = {
	[shade.npc.timber] = {
		say(shade.npc.timber, "Ooh, you must be that 'human'. Your name is Shade? You really are as big as a house! Did someone abandon you because you're useless? Yeah, you look like you'd just sit around and eat all the good scraps."),
		me("I wasn't abandoned, there was an incident..."),
		say(shade.npc.timber, "Oh there's always some kind of 'incident'. But anyway, is that brown rice cake? Mmm, I was getting hungry. Let me have it. Oh, and I've got something for you, too. I worked real hard on those shoes. Honest, I never made anything so big. Tell me if they don't fit and I'll adjust 'em for you."),
	},
	[shade.npc.compass] = {
		say(shade.npc.compass, "Ahem, hem! How terrible... Even the most insignificant creatures have tails, but what happened to you? You can walk on two feet and talk, yet you do not have a tail?"),
		me("Yeah, terrible, whatever... You know, I have no trouble getting around without a tail..."),
		say(shade.npc.compass, "True enough. Well, good thing you're such an optimist! You wouldn't live long otherwise. Now then, let's at least try to make you presentable. We'll start with tying that messy hair up. Use this item."),
	},
	[shade.npc.patience] = {
		say(shade.npc.patience, "Oh, my. You must be... Oh, dear... I just had my first litter, and I was so happy all my kits turned out fine. Your poor parents... They must have been devastated. So don't blame them, okay?"),
		me("I'm fine! This is normal for-"),
		say(shade.npc.patience, "I'm sure it is, sweetie. Now, this is an outfit that I made at the chief's request. He says that clothes can really lift spirits. And you look like you need it."),
	},
	[shade.npc.brook] = {
		say(shade.npc.brook, "You poor thing! How hard your life must be with no tail, no ears... Oh goodness, I want to give you just the BIGGEST hug... But I'd rather not touch you. Oh, bless your heart."),
		me("Um... thanks? (I give up.)"),
		say(shade.npc.brook, "Well, I don't have much, but take this claw. Might help you tidy up your looks, don'tcha know. Come talk to me if anything troubles you! Nothing like a babbling Brook to cheer you up!"),
	},
}

-- The neighbor's piece for one Brown Rice Cake. False when it does not fit
function tutorial.giveNeighborGift(user: User, neighborId: number): boolean
	local gift = tutorial.neighborGift[neighborId]
	if gift == nil then
		return true
	end
	local items: { [number]: number } = {}
	if not user:hasItem(gift) and not user:isWearing(gift) then
		items[gift] = 1
	end
	if user:hasItem(shade.item.brownRiceCake) then
		items[shade.item.brownRiceCake] = -1
	end
	if next(items) == nil then
		return true
	end
	return user:exchange(items)
end

-- q38003_midNPC1-4: the npcSpeech entry is already recorded when this runs
function tutorial.neighbor(npc: Npc, user: User, neighborId: number)
	local given = tutorial.giveNeighborGift(user, neighborId)
	local lines = neighborLines[neighborId]
	if lines ~= nil then
		direction.talk(user, lines)
	end
	if not given then
		npc:sayOk("Make room in your Equip inventory, then ask Silver about my gift.")
	end
end

-- q38996s: Moonbeam points at the Fox God's skills
function tutorial.spiritualPower1(npc: Npc, user: User, quest: Quest)
	npc:sayNext("The Fox God gave you his blessings, so you probably have a new skill! Check your skill window.")
	npc:sayNext("Fox Trot... Spirit Bond... I've never seen these skills before.", { playerSpeaks = true })
	npc:sayNext("They'll be a big help for a slow, weak thing like you. Here, let's talk some more so I can show you how they work!")
	if not quest:start() or not shade.forceCompleteAndPay(user, quest.id) then
		return
	end
	npc:sayOk("Well then, for the next one I will teach you other skills, not just those for attacking.")
end

-- q38997s: the Fox Trot lesson starts. The cast writes record 38999
function tutorial.spiritualPower2Start(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Let's start with #b[Fox Trot]#k. If you really do have ears, perk them up for this!")
	npc:sayNext("#b[Fox Trot]#k is super helpful when you want to move quickly or get close to an enemy. You're way too slow to catch prey, so you need all the help you can get.")
	if not npc:askAccept("Now try using #b[Fox Trot]#k. Oh, and it's a lot easier if you hotkey it and use it that way!") then
		return
	end
	quest:start()
end

-- q38997e: completes once record 38999 shows a Fox Trot cast
function tutorial.spiritualPower2End(npc: Npc, user: User, quest: Quest)
	if record(user, shade.record.foxTrotUsed) ~= "1" then
		npc:sayOk("Try out your [Fox Trot]! You should hotkey the skill for convenience.")
		return
	end
	npc:sayNext("Whaddaya think? Was that amazingly fast, or what? Use this skill to get close to your prey.")
	npc:sayNext("Use this skill when you're using other skills to #binterrupt#k the first one and #bmove#k quickly!")
	npc:sayNext("I know you can be a little slow, Shade. Are you keeping up?")
	if not quest:complete() then
		return
	end
	shade.payExp(user, quest.id)
	npc:sayOk("I'll tell you how to use it to make up for your weakness. Talk to me when you're ready!")
end

-- 38998's two caterpillars on the Fox Tree branch, shared by every Shade here
local caterpillarCount = 2
local caterpillarX = -245
local caterpillarY = -410

-- q38998s: Fox Trot up the tree to the caterpillars
function tutorial.spiritualPower3(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Do you see that caterpillar over there? Waaaaay over there. It's gonna eat up the whole Fox Tree if we leave it there. Now then, what should we do?")
	if not npc:askAccept("I hope you're not thinking of climbing all the way up there! Use #b[Fox Trot]#k to zip up there in a jiffy! Go get'em, go on!") then
		return
	end
	if not quest:start() then
		return
	end
	if user.fieldId == shade.field.foxTree then
		local missing = caterpillarCount - user.field:mobCount(shade.mob.tutorialCaterpillar)
		if missing > 0 then
			user.field:spawnMobs(shade.mob.tutorialCaterpillar, caterpillarX, caterpillarY, missing)
		end
	end
	user:message("Use [Fox Trot] to get to the bugs on the trees!", "gameDesc")
end

return tutorial
