--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act1_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	reactor = {} :: { [string]: (User, Reactor) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local garden = { cygnusX = 60, neinheartX = -140, y = 35 }
local young = { orchid = 1540522, lotus = 1540523, sickOrchid = 1540515, belle = 1540526, grendel = 1540525 }
local doll = common.item.bunnyDoll
local clearDelaySeconds = 3
local pollSeconds = 1
local pollTimer = "poll"
local clearTimerPrefix = "clear"
local killReportEvery = 5
local summonCap = 40
local summonPerHit = 4

local red = { [8240023] = true, [8240032] = true, [8240035] = true, [8240026] = true }
local yellow = { [8240025] = true, [8240037] = true, [8240028] = true }
local blue = { [8240024] = true, [8240036] = true, [8240027] = true }
local summonJellies = { 8240026, 8240027, 8240028 }

type Stage = { field: number, step: number, after: number }

local stages: { Stage } = {
	{ field = F.mind1, step = S.forest, after = F.mind2 },
	{ field = F.mind2, step = S.empress, after = F.mind3 },
	{ field = F.mind3, step = S.promise, after = F.meanwhile },
	{ field = F.mind4, step = S.price, after = F.hospitalAfter },
}

local stage1Finals: { [string]: number } = { box1 = 1, box2 = 2, box3 = 1, box4 = 3, box5 = 2 }
local stage2Piece = "box1"
local stage2Boxes = {
	{ reactor = "rabbitBox1", outPortal = "out01", goal = 20, colour = "Red" },
	{ reactor = "rabbitBox2", outPortal = "out02", goal = 30, colour = "Yellow and Blue" },
}
local stage3Rounds = {
	{ piece = "firstBox", final = 3, colour = red, name = "Red", goal = 20 },
	{ piece = "redBox", final = 3, colour = red, name = "Red", goal = 30 },
	{ piece = "yellowBox", final = 2, colour = yellow, name = "Yellow", goal = 40 },
	{ piece = "blueBox", final = 3, colour = blue, name = "Blue", goal = 50 },
}
local stage4Box = { reactor = "rabbitBox3", outPortal = "out01", goal = 50 }
local stage4Pieces = {
	{ name = "box1", sparkle = 2 },
	{ name = "box2", sparkle = 3 },
	{ name = "box3", sparkle = 4 },
	{ name = "box4", sparkle = 2 },
	{ name = "box5", sparkle = 3 },
	{ name = "box6", sparkle = 4 },
	{ name = "box7", sparkle = 2 },
}

local function stageOf(fieldId: number): Stage?
	for _, stage in stages do
		if stage.field == fieldId then
			return stage
		end
	end
	return nil
end

local function recordKey(fieldId: number): string
	return `m{fieldId}`
end

local function stageRecord(state: { [string]: any }?, fieldId: number): { [string]: any }?
	if state == nil then
		return nil
	end
	local record = state[recordKey(fieldId)]
	if type(record) == "table" then
		return record
	end
	return nil
end

local function stageDone(state: { [string]: any }?, fieldId: number): boolean
	local record = stageRecord(state, fieldId)
	return record ~= nil and record.done == true
end

local function nextStageField(user: User): number?
	local state = common.state(user)
	for _, stage in stages do
		if user:questState(stage.step) ~= 2 then
			if stageDone(state, stage.field) then
				return stage.after
			end
			return stage.field
		end
	end
	return nil
end

local function memoryReady(user: User, stageField: number, step: number): boolean
	if user:questState(step) ~= 1 then
		return false
	end
	return stageDone(common.state(user), stageField) or user.isTester
end

local function guide(user: User, text: string)
	common.plain(user, N.memoryGuide, text)
end

part.enter["enter_350012000"] = function(user: User, _field: Field)
	if common.seen(user, common.scene.ereveMorning) then
		core.go(user, F.ereveRoad)
		return
	end
	direction.begin(user)
	user:setVanish(true)
	user:delay(800)
	user:monologue("\r\n\r\nThe next morning, Ereve.")
	user:monologue("\r\n10 Boogies is safe, but her words are still a riddle.", true)
	user:setVanish(false)
	common.markSeen(user, common.scene.ereveMorning)
	core.go(user, F.ereveRoad)
end

part.enter["enter_350012010"] = function(user: User, _field: Field)
	user:message("Walk left along the path to meet the Empress.")
end

local function roadBeat(user: User, text: string)
	common.talkScene(user)
	common.me(user, text)
	common.endScene(user)
end

part.portal["pt_bhereb0"] = function(user: User, _portal: Portal)
	roadBeat(user, "Ereve feels too calm after a night like that.")
end

part.portal["pt_bhereb1"] = function(user: User, _portal: Portal)
	user:balloonMessage("Knights hurry past, whispering about the raid on Verne Mine.", 3)
end

part.portal["pt_bhereb2"] = function(user: User, _portal: Portal)
	roadBeat(user, "Boogies repeated it the whole flight back. Black Heaven. Why does it sound like a threat?")
end

part.portal["pt_bhereb3"] = function(user: User, _portal: Portal)
	user:balloonMessage("The Empress's garden is just ahead.", 3)
end

part.portal["pt_bhereb4"] = function(user: User, _portal: Portal)
	core.go(user, F.ereveGarden)
end

part.enter["enter_350012020"] = function(user: User, _field: Field)
	if common.seen(user, common.scene.ereveGarden) then
		core.go(user, F.edelstein)
		return
	end
	common.spawn(user, N.cygnus, garden.cygnusX, garden.y)
	common.spawn(user, N.neinheart, garden.neinheartX, garden.y, true)
	common.talkScene(user)
	common.say(user, N.cygnus, 0, "You brought 10 Boogies home. Thank you. She's resting now, but she still can't say much.")
	common.say(user, N.neinheart, 0, "Only the same two words. 'Black Heaven.' I believe I've seen them before.")
	common.say(user, N.neinheart, 1, "This morning's paper. Black Wings agents have been passing orders through the crossword for months.")
	common.still(user, "anagram", 3500)
	user:delay(3500)
	common.still(user, "anagram_text0", 3000)
	user:delay(3000)
	common.still(user, "anagram_text1", 3000)
	user:delay(3000)
	common.say(user, N.neinheart, 0, "Rearrange today's answers and they spell a message: #rBLACK HEAVEN IS READY#k.")
	common.say(user, N.cygnus, 1, "Ready for what? We have to know before they strike.")
	common.say(user, N.neinheart, 1, "One person might know. Orchid, a former Black Wings commander. The Resistance keeps her in their hospital in Edelstein.")
	common.say(user, N.cygnus, 2, "Please go to her. Find out what Black Heaven is.")
	common.endScene(user)
	common.markSeen(user, common.scene.ereveGarden)
	core.go(user, F.edelstein)
end

part.enter["enter_350012030"] = function(user: User, _field: Field)
	if not common.seen(user, common.scene.edelstein) then
		common.talkScene(user)
		common.me(user, "Edelstein. The Resistance hospital is hidden down in their headquarters.")
		common.endScene(user)
		common.markSeen(user, common.scene.edelstein)
	end
	common.next(user, "hospital")
end

part.enter["350013000_enter"] = function(user: User, _field: Field)
	if user:questState(S.price) == 2 then
		if user:questState(S.complete) == 1 then
			core.go(user, F.corridor)
		end
		return
	end
	if common.seen(user, common.scene.hospital) then
		if user:questState(Q.memories) ~= 0 then
			user:message("Touch Grendel's Mirror to enter Orchid's memories.")
		end
		return
	end
	common.talkScene(user)
	common.say(user, N.claudine, 0, "You must be the one Neinheart sent. Orchid hasn't said a word since the Resistance brought her in.")
	common.say(user, N.cygnus, 0, "We need what she knows. But not by hurting her.")
	common.me(user, "How do you question someone who won't even wake up?")
	common.say(user, N.claudine, 1, "Belle has an idea. Talk to her.")
	common.endScene(user)
	common.markSeen(user, common.scene.hospital)
	user:message("Talk to Belle.")
end

part.quest[Q.belle] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.plain(user, N.belle, "Orchid ran the Black Wings. Whatever Black Heaven is, the answer is locked in her head.")
		common.plain(user, N.belle, "I'd shake her awake myself, but Claudine says that could shatter what's left of her mind.")
		common.plain(user, N.belle, "Grendel claims he knows a gentler way. Go ask the old man.")
		if quest.state == 0 then
			quest:forceStart()
		end
		quest:forceComplete()
		user:message("Talk to Grendel the Really Old.")
	end,
}

part.quest[Q.memories] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.plain(user, N.grendel, "Ah, Belle sent you. Good. The power of magic is quite grand, you know.")
		common.plain(user, N.grendel, "My mirror can carry a mind into another's memories. Orchid's are a tangle, but a little guide will show you the way.")
		common.plain(user, N.grendel, "Mind you, memories don't care for visitors. Things in there may push back. Touch the mirror when you're ready.")
		if quest.state == 0 then
			quest:forceStart()
		end
		user:message("Touch Grendel's Mirror to enter Orchid's memories.")
	end,
}

part.npc["BlackHeavenInDream_enter"] = function(npc: Npc, user: User)
	if user.fieldId ~= F.hospital and user.fieldId ~= F.meanwhile then
		return
	end
	local memories = user:quest(Q.memories)
	if memories.state == 0 then
		npc:sayOk("The mirror shows only your own reflection. Grendel might know how it works.", { noEsc = true })
		return
	end
	local target = nextStageField(user)
	if target == nil then
		npc:sayOk("The surface is still. Orchid's memories are quiet now.", { noEsc = true })
		return
	end
	if not npc:askYesNo("The mirror ripples. Step into Orchid's memories?", { noEsc = true }) then
		return
	end
	if memories.state == 1 then
		core.record(user, Q.memories, "no", "1")
		memories:forceComplete()
	end
	core.go(user, target)
end

local function memoryForest(user: User)
	common.talkScene(user)
	common.cinematic(user, "forestmemory_back", 16000)
	common.cinematic(user, "forestmemory_eff", 16000)
	user:delay(1500)
	common.plain(user, N.curiousSpirit, "Look, look! Something bright is coming through the trees!")
	common.plain(user, N.gruffSpirit, "Stay behind me. Bright things burn.")
	common.plain(user, N.whiteMage, "Little spirits of the dark wood. You have no shape and no voice beyond these trees.")
	common.plain(user, N.whiteMage, "I can give you bodies. Hands to hold, eyes to see the whole world. Will you follow me?")
	common.cinematic(user, "forestmemory_orca1", 6000)
	common.cinematic(user, "forestmemory_sw1", 6000)
	common.plain(user, N.curiousSpirit, "A body! Did you hear that? We could go anywhere!")
	common.plain(user, N.gruffSpirit, "...If you go, I go. That's how it's always been.")
	common.me(user, "Those two spirits... they became Orchid and Lotus.")
	common.endScene(user)
end

local function memoryEmpress(user: User)
	common.talkScene(user)
	user:blind(true, 160, 0, 0, 0, 800)
	user:delay(800)
	common.plain(user, young.orchid, "The Black Mage gave us a place. Commanders! Now the whole world fears us.")
	common.plain(user, young.lotus, "Only the Empress still stands against him. One more blow and it's over.")
	common.plain(user, N.aria, "You were spirits once. You could have become anything... and you chose this.")
	user:blind(false, 0, 0, 0, 0, 800)
	common.me(user, "Empress Aria... They were the ones who struck her down.")
	common.endScene(user)
end

local function memoryPromise(user: User)
	common.talkScene(user)
	common.cinematic(user, "lastword_back", 14000)
	common.cinematic(user, "lastword_glow", 14000)
	common.cinematic(user, "lastword_sw", 14000)
	common.cinematic(user, "lastword_orca", 14000)
	user:delay(1200)
	common.plain(user, N.phantom, "That was for Aria.")
	common.plain(user, young.lotus, "Orchid... I can't... feel my hands...")
	common.plain(user, young.orchid, "Don't you dare leave me! I'll find a way. Whatever it takes, I'll bring you back!")
	common.me(user, "So that's what Orchid has been chasing all this time.")
	common.endScene(user)
end

local function memoryPrice(user: User)
	common.talkScene(user)
	common.screen(user, "gal")
	user:delay(2000)
	common.say(user, N.gelimer, 0, "Bring back the dead? Possible. With enough power, and the proper vessel.")
	common.plain(user, young.orchid, "Name your price.")
	common.say(user, N.gelimer, 1, "Resources. Materials. A great deal of them. I wish to build something... a tiny airship. Nothing to worry about.")
	common.me(user, "A 'tiny' airship... That's Black Heaven!")
	common.endScene(user)
end

part.enter["350013100_enter"] = function(user: User, _field: Field)
	if user:questState(S.forest) == 2 then
		return
	end
	if stageDone(common.state(user), F.mind1) then
		core.go(user, F.mind2)
		return
	end
	core.voice(user, "rabbit/1")
	if common.seen(user, common.scene.mind1) then
		return
	end
	common.talkScene(user)
	guide(user, "Hello, hello! I'm your Memory Guide. Orchid's memories are in a terrible muddle, so we tidy them up!")
	guide(user, "Five pieces of this memory are turned the wrong way. Hit them with a normal attack to turn them.")
	guide(user, "Places that sparkle let you float, so use them to reach the high pieces. When every piece fits, the memory opens.")
	common.endScene(user)
	common.markSeen(user, common.scene.mind1)
end

local function stage2Intro(user: User)
	if common.seen(user, common.scene.mind2) then
		return
	end
	common.talkScene(user)
	guide(user, "This memory wants Bunny Dolls. The Red Pop Jellies carry them.")
	guide(user, "Bring 20 to the first box, then 30 more from the Yellow and Blue Pops to the second. The boxes take every doll you have, extras too.")
	guide(user, "After that, turn the last piece and the memory will open.")
	common.endScene(user)
	common.markSeen(user, common.scene.mind2)
end

part.enter["350013200_enter"] = function(user: User, _field: Field)
	if memoryReady(user, F.mind1, S.forest) then
		memoryForest(user)
		common.finishStep(user, S.forest, U.forest)
		core.step(user, S.empress, false)
	end
	if user:questState(S.empress) == 2 or user:questState(S.forest) ~= 2 then
		return
	end
	if stageDone(common.state(user), F.mind2) then
		core.go(user, F.mind3)
		return
	end
	stage2Intro(user)
end

part.enter["BalckHeaveInDream_Stage3_enter"] = function(user: User, _field: Field)
	if memoryReady(user, F.mind2, S.empress) then
		memoryEmpress(user)
		common.finishStep(user, S.empress, U.empress)
		core.step(user, S.promise, false)
	end
	if user:questState(S.promise) == 2 or user:questState(S.empress) ~= 2 then
		return
	end
	if stageDone(common.state(user), F.mind3) then
		core.go(user, F.meanwhile)
		return
	end
	if common.seen(user, common.scene.mind3) then
		return
	end
	common.talkScene(user)
	guide(user, "Brr! These pieces are frozen stiff. Defeat Pop Jellies of the right colour and they'll thaw.")
	guide(user, "20 Red Pops first, then 30 Red, then 40 Yellow, and 50 Blue at the end. I'll tell you when a piece can turn.")
	common.endScene(user)
	common.markSeen(user, common.scene.mind3)
end

part.enter["enter_350013400"] = function(user: User, _field: Field)
	if memoryReady(user, F.mind3, S.promise) then
		memoryPromise(user)
		common.finishStep(user, S.promise, U.promise)
		core.step(user, S.price, false)
	end
	if user:questState(S.price) == 2 or user:questState(S.promise) ~= 2 then
		return
	end
	if not common.seen(user, common.scene.meanwhile) then
		common.talkScene(user)
		common.say(user, N.claudine, 2, "Her pulse just jumped. Whatever you're seeing in there, it's hitting her hard.")
		common.plain(user, young.grendel, "One memory left, I think. The deepest one. Back into the mirror, quickly now.")
		common.plain(user, young.belle, "And if she wakes up swinging, I've got her.")
		common.endScene(user)
		common.markSeen(user, common.scene.meanwhile)
	end
	user:message("Touch Grendel's Mirror to enter the last memory.")
end

part.enter["350013500_enter"] = function(user: User, _field: Field)
	if user:questState(S.price) ~= 1 then
		return
	end
	if stageDone(common.state(user), F.mind4) then
		core.go(user, F.hospitalAfter)
		return
	end
	core.voice(user, "rabbit/2")
	if common.seen(user, common.scene.mind4) then
		return
	end
	common.talkScene(user)
	guide(user, "The last memory! It wants 50 Bunny Dolls. Hit the box in the middle and the Pop Jellies come running.")
	guide(user, "Once the box takes the dolls, the seven pieces thaw one at a time. Turn each one as it wakes, first to last.")
	common.endScene(user)
	common.markSeen(user, common.scene.mind4)
end

part.enter["enter_350013600"] = function(user: User, _field: Field)
	if memoryReady(user, F.mind4, S.price) then
		memoryPrice(user)
		common.finishStep(user, S.price, U.price)
		core.step(user, S.complete, false)
	end
	if user:questState(S.price) ~= 2 or user:questState(S.complete) ~= 1 then
		return
	end
	common.talkScene(user)
	user:delay(1200)
	common.plain(user, young.sickOrchid, "...Lotus...")
	common.me(user, "She said Lotus. Whatever Black Heaven is, it's all for Lotus.")
	common.endScene(user)
	core.go(user, F.corridor)
end

part.enter["enter_350013601"] = function(user: User, _field: Field)
	if user:questState(S.complete) ~= 1 then
		return
	end
	common.talkScene(user)
	common.cinematic(user, "3men_back", 20000)
	common.cinematic(user, "3men_1", 20000)
	common.cinematic(user, "3men_2", 20000)
	common.cinematic(user, "3men_3", 20000)
	user:delay(1500)
	common.say(user, N.gelimer, 0, "The Cygnus Knights' little spy slipped away. No matter. The work is nearly done.")
	common.portrait(user, N.arkarium, "Your toy had better be worth everything Orchid poured into it, Gelimer.")
	common.portrait(user, N.hilla, "A toy? I hear it can blot out the sun. I like it already.")
	common.say(user, N.gelimer, 1, "Black Heaven will fly. And then Maple World will learn what true power looks like.")
	common.endScene(user)
	core.exp(user, U.complete)
	core.finishAct(user, common.number, S.complete)
	core.startAct(user, require("lib/black_heaven_act2"))
end

part.portal["goto_350013000"] = function(user: User, _portal: Portal)
	core.go(user, F.hospital)
end

local hints: { [string]: string } = {
	howto01 = "Hit a crooked piece with a normal attack to turn it.",
	howto02 = "The sparkling air lets you float. Swim up to reach the high piece.",
	howto03 = "Feed the box its Bunny Dolls to pass. Red Pops carry them.",
	howto04 = "This piece is frozen. Defeat the Pop Jellies of its colour to thaw it.",
	howto05 = "Float through the sparkles. The other pieces wait on the far side.",
	howto06 = "Hit the box in the middle to call every Pop Jelly to it.",
	howto07 = "Turn the pieces in order as they thaw, first to last.",
}

for name, text in hints do
	part.portal[name] = function(user: User, _portal: Portal)
		local state = common.state(user)
		if state == nil or state[`hint{name}`] == true then
			return
		end
		user:signalInstance("hint", name)
		user:balloonMessage(text, 4)
	end
end

part.portal["BHID_gogoInmap1"] = function(user: User, _portal: Portal)
	user:teleport("gogo2")
end

part.portal["BHID_gogoInmap2"] = function(user: User, _portal: Portal)
	user:teleport("gogo1")
end

local function handIn(user: User, portal: Portal, box: number, goal: number, outPortal: string, done: boolean)
	if done then
		user:teleport(outPortal)
		return
	end
	local count = user:itemCount(doll)
	if count < goal then
		user:message(`The box wants {goal} Bunny Dolls. You have {count}.`)
		portal:refuse()
		return
	end
	user:removeItem(doll, count)
	user:signalInstance("handIn", user.fieldId, box)
	user:message(`The box swallows all {count} Bunny Dolls.`)
	user:teleport(outPortal)
end

part.portal["BHID_02_Portal_1"] = function(user: User, portal: Portal)
	local record = stageRecord(common.state(user), F.mind2)
	if user.fieldId ~= F.mind2 or record == nil then
		portal:refuse()
		return
	end
	local box = stage2Boxes[1]
	handIn(user, portal, 1, box.goal, box.outPortal, record.handed1 == true)
end

part.portal["BHID_02_Portal_2"] = function(user: User, portal: Portal)
	local record = stageRecord(common.state(user), F.mind2)
	if user.fieldId ~= F.mind2 or record == nil then
		portal:refuse()
		return
	end
	local box = stage2Boxes[2]
	handIn(user, portal, 2, box.goal, box.outPortal, record.handed2 == true)
end

part.portal["BHID_04_Portal"] = function(user: User, portal: Portal)
	local record = stageRecord(common.state(user), F.mind4)
	if user.fieldId ~= F.mind4 or record == nil then
		portal:refuse()
		return
	end
	handIn(user, portal, 1, stage4Box.goal, stage4Box.outPortal, record.handed1 == true)
end

local scriptOutBack: { [number]: { [string]: string } } = {
	[F.mind2] = { out01 = "in01", out02 = "in02" },
	[F.mind4] = { out01 = "in01" },
}

part.portal["script_out"] = function(user: User, portal: Portal)
	local backs = scriptOutBack[user.fieldId]
	local back = if backs ~= nil then backs[portal.name] else nil
	if back == nil then
		portal:refuse()
		return
	end
	user:teleport(back)
end

local function signalPiece(user: User, _reactor: Reactor)
	user:signalInstance("piece", user.fieldId)
end

for _, action in { "BH_InDream_Stage1_01", "BH_InDream_Stage1_02", "BH_InDream_Stage1_03", "BH_InDream_Stage2_02", "BH_InDream_Stage3_01", "BH_InDream_Stage3_02", "BH_InDream_Stage4_01", "BH_InDream_Stage4_02", "BH_InDream_Stage4_03" } do
	part.reactor[action] = signalPiece
end

part.reactor["BH_summonJelly"] = function(user: User, reactor: Reactor)
	if user.fieldId ~= F.mind4 or user.field:mobCount() >= summonCap then
		return
	end
	for index = 1, summonPerHit do
		user.field:spawnMobs(summonJellies[(index - 1) % #summonJellies + 1], reactor.x, reactor.y, 1)
	end
	user:balloonMessage("The Pop Jellies come bouncing toward the box!", 3)
end

local function fieldUsers(instance: Instance, fieldId: number): { number }
	local ids: { number } = {}
	local field = instance:field(fieldId)
	if field ~= nil then
		for _, entry in field:users() do
			table.insert(ids, entry.id)
		end
	end
	return ids
end

local function tell(instance: Instance, fieldId: number, text: string)
	for _, id in fieldUsers(instance, fieldId) do
		instance:message(id, text)
	end
end

local function setReactor(instance: Instance, fieldId: number, name: string, state: number)
	local field = instance:field(fieldId)
	if field ~= nil then
		field:setReactorState(name, state)
	end
end

local function reactorState(instance: Instance, fieldId: number, name: string): number
	local field = instance:field(fieldId)
	if field == nil then
		return -1
	end
	local reactor = field:reactorByName(name)
	if reactor == nil then
		return -1
	end
	return reactor.state or -1
end

local function newRecord(): { [string]: any }
	return { done = false, handed1 = false, handed2 = false, round = 1, kills = 0, unlocked = false, next = 0 }
end

local function stageReactorNames(fieldId: number): { string }
	if fieldId == F.mind1 then
		return { "box1", "box2", "box3", "box4", "box5" }
	elseif fieldId == F.mind2 then
		return { stage2Piece, stage2Boxes[1].reactor, stage2Boxes[2].reactor }
	elseif fieldId == F.mind3 then
		local names: { string } = {}
		for _, round in stage3Rounds do
			table.insert(names, round.piece)
		end
		return names
	elseif fieldId == F.mind4 then
		local names: { string } = { stage4Box.reactor }
		for _, piece in stage4Pieces do
			table.insert(names, piece.name)
		end
		return names
	end
	return {}
end

local function resetStage(instance: Instance, characterId: number, fieldId: number)
	instance.state[recordKey(fieldId)] = newRecord()
	for _, name in stageReactorNames(fieldId) do
		setReactor(instance, fieldId, name, 0)
	end
	if fieldId == F.mind2 or fieldId == F.mind4 then
		local held = instance:itemCount(characterId, doll)
		if held > 0 then
			instance:takeItem(characterId, doll, held)
		end
	end
end

local function completeStage(instance: Instance, fieldId: number, record: { [string]: any })
	if record.done == true then
		return
	end
	record.done = true
	tell(instance, fieldId, "The last piece clicks into place. The memory begins to open...")
	instance:setTimer(`{clearTimerPrefix}{fieldId}`, clearDelaySeconds)
end

local function checkStage1(instance: Instance, record: { [string]: any })
	for name, final in stage1Finals do
		if reactorState(instance, F.mind1, name) < final then
			return
		end
	end
	completeStage(instance, F.mind1, record)
end

local function checkStage2(instance: Instance, record: { [string]: any })
	if reactorState(instance, F.mind2, stage2Piece) < 1 then
		return
	end
	if record.handed1 ~= true or record.handed2 ~= true then
		setReactor(instance, F.mind2, stage2Piece, 0)
		tell(instance, F.mind2, "The piece will not turn yet. Fill both boxes with Bunny Dolls first.")
		return
	end
	completeStage(instance, F.mind2, record)
end

local function checkStage3(instance: Instance, record: { [string]: any })
	local round = stage3Rounds[record.round]
	if round == nil or record.unlocked ~= true then
		return
	end
	if reactorState(instance, F.mind3, round.piece) < round.final then
		return
	end
	record.round += 1
	record.kills = 0
	record.unlocked = false
	local nextRound = stage3Rounds[record.round]
	if nextRound == nil then
		completeStage(instance, F.mind3, record)
		return
	end
	tell(instance, F.mind3, `The piece fits! Now defeat {nextRound.goal} {nextRound.name} Pop Jellies.`)
end

local function checkStage4(instance: Instance, record: { [string]: any })
	local piece = stage4Pieces[record.next]
	if piece == nil then
		return
	end
	if reactorState(instance, F.mind4, piece.name) < piece.sparkle then
		return
	end
	setReactor(instance, F.mind4, piece.name, piece.sparkle + 1)
	record.next += 1
	local nextPiece = stage4Pieces[record.next]
	if nextPiece == nil then
		completeStage(instance, F.mind4, record)
		return
	end
	setReactor(instance, F.mind4, nextPiece.name, 1)
	tell(instance, F.mind4, `Piece {record.next - 1} of 7 fits. The next piece thaws.`)
end

local function checkStage(instance: Instance, fieldId: number)
	local record = stageRecord(instance.state, fieldId)
	if record == nil or record.done == true then
		return
	end
	if fieldId == F.mind1 then
		checkStage1(instance, record)
	elseif fieldId == F.mind2 then
		checkStage2(instance, record)
	elseif fieldId == F.mind3 then
		checkStage3(instance, record)
	elseif fieldId == F.mind4 then
		checkStage4(instance, record)
	end
end

local function anyStageActive(instance: Instance): boolean
	for _, stage in stages do
		local record = stageRecord(instance.state, stage.field)
		if record ~= nil and record.done ~= true and #fieldUsers(instance, stage.field) > 0 then
			return true
		end
	end
	return false
end

local function armPoll(instance: Instance)
	if instance.state.polling == true then
		return
	end
	instance.state.polling = true
	instance:setTimer(pollTimer, pollSeconds)
end

local function reportKills(instance: Instance, killerId: number, count: number, goal: number, what: string)
	if killerId == 0 then
		return
	end
	if count == goal or (count < goal and count % killReportEvery == 0) then
		instance:message(killerId, `{what}: {math.min(count, goal)}/{goal}`)
	end
end

local function creditedPlayer(instance: Instance, killerId: number): number
	if killerId ~= 0 then
		return killerId
	end
	local members = instance:members()
	return members[1] or 0
end

local function grantDoll(instance: Instance, killerId: number, goal: number)
	local player = creditedPlayer(instance, killerId)
	if player == 0 then
		return
	end
	instance:giveItem(player, doll, 1)
	reportKills(instance, player, instance:itemCount(player, doll), goal, "Bunny Dolls")
end

local function onMindMobDie(instance: Instance, templateId: number, fieldId: number, killerId: number)
	local record = stageRecord(instance.state, fieldId)
	if record == nil or record.done == true then
		return
	end
	if fieldId == F.mind2 then
		if record.handed1 ~= true and red[templateId] then
			grantDoll(instance, killerId, stage2Boxes[1].goal)
		elseif record.handed1 == true and record.handed2 ~= true and (yellow[templateId] or blue[templateId]) then
			grantDoll(instance, killerId, stage2Boxes[2].goal)
		end
	elseif fieldId == F.mind3 then
		local round = stage3Rounds[record.round]
		if round == nil or record.unlocked == true or not round.colour[templateId] then
			return
		end
		record.kills += 1
		reportKills(instance, creditedPlayer(instance, killerId), record.kills, round.goal, `{round.name} Pop Jellies`)
		if record.kills >= round.goal then
			record.unlocked = true
			setReactor(instance, F.mind3, round.piece, 1)
			tell(instance, F.mind3, "A frozen piece thaws. Hit it to turn it into place.")
		end
	elseif fieldId == F.mind4 then
		if record.handed1 ~= true and (red[templateId] or yellow[templateId] or blue[templateId]) then
			grantDoll(instance, killerId, stage4Box.goal)
		end
	end
end

local function onHandIn(instance: Instance, fieldId: any, box: any)
	if type(fieldId) ~= "number" or type(box) ~= "number" then
		return
	end
	local record = stageRecord(instance.state, fieldId)
	if record == nil or record.done == true then
		return
	end
	if fieldId == F.mind2 then
		local entry = stage2Boxes[box]
		if entry == nil then
			return
		end
		record[`handed{box}`] = true
		setReactor(instance, fieldId, entry.reactor, 1)
		if box == 1 then
			tell(instance, fieldId, "The box is full. Now gather 30 Bunny Dolls from the Yellow and Blue Pops.")
		else
			tell(instance, fieldId, "The box is full. Turn the last piece to open the memory.")
		end
	elseif fieldId == F.mind4 and box == 1 and record.handed1 ~= true then
		record.handed1 = true
		record.next = 1
		setReactor(instance, fieldId, stage4Box.reactor, 1)
		setReactor(instance, fieldId, stage4Pieces[1].name, 1)
		tell(instance, fieldId, "The box is full. The first piece thaws.")
	end
end

part.hooks.hospital = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		if stageOf(fieldId) == nil then
			return
		end
		if not stageDone(instance.state, fieldId) then
			resetStage(instance, user.id, fieldId)
			if fieldId == F.mind3 then
				tell(instance, fieldId, `Defeat {stage3Rounds[1].goal} Red Pop Jellies to thaw the first piece.`)
			end
		end
		armPoll(instance)
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, _mobId: number)
		onMindMobDie(instance, templateId, fieldId, killerId)
	end,
	onReactorHit = function(instance: Instance, _templateId: number, _name: string, fieldId: number, _characterId: number, _state: number, _x: number, _y: number)
		checkStage(instance, fieldId)
	end,
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, b: any, _c: any, _d: any)
		if name == "piece" and type(a) == "number" then
			checkStage(instance, a)
		elseif name == "handIn" then
			onHandIn(instance, a, b)
		elseif name == "hint" and type(a) == "string" and hints[a] ~= nil then
			instance.state[`hint{a}`] = true
		end
	end,
	onTimer = function(instance: Instance, name: string)
		if name == pollTimer then
			instance.state.polling = false
			for _, stage in stages do
				checkStage(instance, stage.field)
			end
			if anyStageActive(instance) then
				armPoll(instance)
			end
			return
		end
		for _, stage in stages do
			if name == `{clearTimerPrefix}{stage.field}` then
				for _, id in fieldUsers(instance, stage.field) do
					instance:warp(id, stage.after, 0)
				end
				return
			end
		end
	end,
}

return part
